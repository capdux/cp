// Core comptime Sequence engine for enum-iterator (crates.io/enum-iterator@2.3.0).
// Supports enums, structs, tuples, tagged unions, optionals, fixed arrays,
// bool, void, small integers (<= 16 bits), Ordering, Poll(T), and custom Sequence types.

const std = @import("std");

/// Three-way ordering enum matching Rust `core::cmp::Ordering`.
pub enum Ordering: i8 {
    Less = -1,
    Equal = 0,
    Greater = 1,

    pub fn fromInt(v: i8): Ordering? {
        if (v == -1) return .Less;
        if (v == 0) return .Equal;
        if (v == 1) return .Greater;
        return null;
    }

    pub fn toInt(): i8 {
        return @intFromEnum(_);
    }

    pub fn reverse(): Ordering {
        return switch (_) {
            .Less => .Greater,
            .Equal => .Equal,
            .Greater => .Less,
        };
    }

    pub fn isLt(): bool {
        return _ == .Less;
    }

    pub fn isEq(): bool {
        return _ == .Equal;
    }

    pub fn isGt(): bool {
        return _ == .Greater;
    }
}

/// Async poll state matching Rust `core::task::Poll<T>`.
pub fn Poll(comptime T: type): type {
    return union(enum) {
        Ready: T,
        Pending: void,

        pub const Self = @This();

        pub fn isReady(): bool {
            return switch (_) {
                .Ready => true,
                .Pending => false,
            };
        }

        pub fn isPending(): bool {
            return switch (_) {
                .Ready => false,
                .Pending => true,
            };
        }

        pub fn readyValue(): T? {
            return switch (_) {
                .Ready => |v| v,
                .Pending => null,
            };
        }
    };
}

/// Empty uninhabited enum (cardinality 0), equivalent to `core::convert::Infallible`.
pub enum Infallible {}

/// Returns true if `T` defines a custom manual Sequence implementation
/// (`CARDINALITY`, `seqFirst`, `seqLast`, `seqNext`, `seqPrevious`).
pub fn hasCustomSequence(comptime T: type): bool {
    const info = @typeInfo(T);
    const can_have_decls = switch (info) {
        .@"struct", .@"enum", .@"union" => true,
        else => false,
    };
    if (!can_have_decls) return false;
    return @hasDecl(T, "CARDINALITY") &&
        @hasDecl(T, "seqFirst") &&
        @hasDecl(T, "seqLast") &&
        @hasDecl(T, "seqNext") &&
        @hasDecl(T, "seqPrevious");
}

/// Computes `base ^ exp` at compile time for array cardinality.
fn comptimePow(comptime base: usize, comptime exp: usize): usize {
    comptime let acc: usize = 1;
    comptime let i: usize = 0;
    inline while (i < exp) {
        acc = acc * base;
        i += 1;
    }
    return acc;
}

/// Returns the total number of distinct values (cardinality) of finite type `T`.
pub fn cardinality(comptime T: type): usize {
    if (comptime hasCustomSequence(T)) {
        return T.CARDINALITY;
    }
    if (T == bool) return 2;
    if (T == void) return 1;

    const info = @typeInfo(T);
    switch (info) {
        .int => |int_info| {
            if (int_info.bits > 16) {
                @compileError("enum-iterator: integer cardinality supported up to 16 bits");
            }
            return comptime comptimePow(2, int_info.bits);
        },
        .@"enum" => |enum_info| {
            return enum_info.field_names.len;
        },
        .optional => |opt_info| {
            return comptime cardinality(opt_info.child) + 1;
        },
        .array => |arr_info| {
            return comptime comptimePow(cardinality(arr_info.child), arr_info.len);
        },
        .@"struct" => |struct_info| {
            comptime let prod: usize = 1;
            comptime let idx: usize = 0;
            inline while (idx < struct_info.field_types.len) {
                prod = prod * comptime cardinality(struct_info.field_types[idx]);
                idx += 1;
            }
            return prod;
        },
        .@"union" => |union_info| {
            if (union_info.tag_type == null) {
                @compileError("enum-iterator: untagged unions are not supported");
            }
            comptime let sum: usize = 0;
            comptime let idx: usize = 0;
            inline while (idx < union_info.field_types.len) {
                sum = sum + comptime cardinality(union_info.field_types[idx]);
                idx += 1;
            }
            return sum;
        },
        else => @compileError("enum-iterator: unsupported type for Sequence"),
    }
}

/// Returns the first value of type `T`, or `null` if `T` is uninhabited (cardinality 0).
pub fn first(comptime T: type): T? {
    if (comptime hasCustomSequence(T)) {
        return T.seqFirst();
    }
    if (T == bool) return false;
    if (T == void) return std.mem.zeroes(void);

    const info = @typeInfo(T);
    switch (info) {
        .int => {
            return std.math.minInt(T);
        },
        .@"enum" => |enum_info| {
            if (enum_info.field_values.len == 0) return null;
            return @enumFromInt(enum_info.field_values[0]);
        },
        .optional => {
            return @as(T, null);
        },
        .array => |arr_info| {
            if (arr_info.len == 0) {
                let empty: T = undefined;
                return empty;
            }
            const elem = first(arr_info.child) orelse return null;
            let arr: [arr_info.len]arr_info.child = undefined;
            for (i of 0..arr_info.len) {
                arr[i] = @as(arr_info.child, elem);
            }
            return @as(T, arr);
        },
        .@"struct" => |struct_info| {
            let out: T = undefined;
            comptime let idx: usize = 0;
            inline while (idx < struct_info.field_names.len) {
                const fname = struct_info.field_names[idx];
                const ftype = struct_info.field_types[idx];
                const fv = first(ftype) orelse return null;
                @field(out, fname) = fv;
                idx += 1;
            }
            return out;
        },
        .@"union" => |union_info| {
            comptime let idx: usize = 0;
            inline while (idx < union_info.field_names.len) {
                const fname = union_info.field_names[idx];
                const ftype = union_info.field_types[idx];
                if (fv := first(ftype)) {
                    return @unionInit(T, fname, fv);
                }
                idx += 1;
            }
            return null;
        },
        else => @compileError("enum-iterator: unsupported type for first()"),
    }
}

/// Returns the last value of type `T`, or `null` if `T` is uninhabited (cardinality 0).
pub fn last(comptime T: type): T? {
    if (comptime hasCustomSequence(T)) {
        return T.seqLast();
    }
    if (T == bool) return true;
    if (T == void) return std.mem.zeroes(void);

    const info = @typeInfo(T);
    switch (info) {
        .int => {
            return std.math.maxInt(T);
        },
        .@"enum" => |enum_info| {
            if (enum_info.field_values.len == 0) return null;
            return @enumFromInt(enum_info.field_values[enum_info.field_values.len - 1]);
        },
        .optional => |opt_info| {
            const inner_last = last(opt_info.child);
            return inner_last;
        },
        .array => |arr_info| {
            if (arr_info.len == 0) {
                let empty: T = undefined;
                return empty;
            }
            const elem = last(arr_info.child) orelse return null;
            let arr: [arr_info.len]arr_info.child = undefined;
            for (i of 0..arr_info.len) {
                arr[i] = @as(arr_info.child, elem);
            }
            return @as(T, arr);
        },
        .@"struct" => |struct_info| {
            let out: T = undefined;
            comptime let idx: usize = 0;
            inline while (idx < struct_info.field_names.len) {
                const fname = struct_info.field_names[idx];
                const ftype = struct_info.field_types[idx];
                const fv = last(ftype) orelse return null;
                @field(out, fname) = fv;
                idx += 1;
            }
            return out;
        },
        .@"union" => |union_info| {
            const n = union_info.field_names.len;
            comptime let idx: usize = n;
            inline while (idx > 0) {
                idx -= 1;
                const fname = union_info.field_names[idx];
                const ftype = union_info.field_types[idx];
                if (fv := last(ftype)) {
                    return @unionInit(T, fname, fv);
                }
            }
            return null;
        },
        else => @compileError("enum-iterator: unsupported type for last()"),
    }
}

/// Returns the next value after `x` in sequence order, or `null` if `x` is the last value.
pub fn next(comptime T: type, x: T): T? {
    if (comptime hasCustomSequence(T)) {
        return T.seqNext(x);
    }
    if (T == bool) {
        if (!x) return true;
        return null;
    }
    if (T == void) return null;

    const info = @typeInfo(T);
    switch (info) {
        .int => {
            if (x == std.math.maxInt(T)) return null;
            return @as(T, x + 1);
        },
        .@"enum" => |enum_info| {
            if (enum_info.field_values.len == 0) return null;
            const cur_int = @intFromEnum(x);
            comptime let i: usize = 0;
            inline while (i < enum_info.field_values.len) {
                if (cur_int == enum_info.field_values[i]) {
                    if (i + 1 < enum_info.field_values.len) {
                        return @enumFromInt(enum_info.field_values[i + 1]);
                    }
                    return null;
                }
                i += 1;
            }
            return null;
        },
        .optional => |opt_info| {
            if (inner := x) {
                if (nxt := next(opt_info.child, inner)) {
                    return @as(T, nxt);
                }
                return null;
            } else {
                if (fst := first(opt_info.child)) {
                    return @as(T, fst);
                }
                return null;
            }
        },
        .array => |arr_info| {
            if (arr_info.len == 0) return null;
            let arr: [arr_info.len]arr_info.child = @as([arr_info.len]arr_info.child, x);
            let idx: usize = arr_info.len;
            while (idx > 0) {
                idx -= 1;
                if (nxt := next(arr_info.child, arr[idx])) {
                    arr[idx] = @as(arr_info.child, nxt);
                    return @as(T, arr);
                }
                const reset_val = first(arr_info.child) orelse return null;
                arr[idx] = @as(arr_info.child, reset_val);
            }
            return null;
        },
        .@"struct" => |struct_info| {
            const n = struct_info.field_names.len;
            if (n == 0) return null;
            let out: T = undefined;
            out = x;
            let carry: bool = true;
            comptime let idx: usize = n;
            inline while (idx > 0) {
                idx -= 1;
                const fname = struct_info.field_names[idx];
                const ftype = struct_info.field_types[idx];
                if (carry) {
                    if (nxt := next(ftype, @field(out, fname))) {
                        @field(out, fname) = nxt;
                        carry = false;
                    } else {
                        const reset_val = first(ftype) orelse return null;
                        @field(out, fname) = reset_val;
                    }
                }
            }
            if (carry) return null;
            return out;
        },
        .@"union" => |union_info| {
            const TagType = union_info.tag_type.?;
            const cur_tag: TagType = std.meta.activeTag(x);
            comptime let i: usize = 0;
            inline while (i < union_info.field_names.len) {
                const fname = union_info.field_names[i];
                const ftype = union_info.field_types[i];
                const f_tag = @field(TagType, fname);
                if (cur_tag == f_tag) {
                    const payload = @field(x, fname);
                    if (nxt_payload := next(ftype, payload)) {
                        return @unionInit(T, fname, nxt_payload);
                    }
                    // Advance to first inhabited subsequent variant
                    comptime let j: usize = i + 1;
                    inline while (j < union_info.field_names.len) {
                        const nfname = union_info.field_names[j];
                        const nftype = union_info.field_types[j];
                        if (nf_first := first(nftype)) {
                            return @unionInit(T, nfname, nf_first);
                        }
                        j += 1;
                    }
                    return null;
                }
                i += 1;
            }
            return null;
        },
        else => @compileError("enum-iterator: unsupported type for next()"),
    }
}

/// Returns the previous value before `x` in sequence order, or `null` if `x` is the first value.
pub fn previous(comptime T: type, x: T): T? {
    if (comptime hasCustomSequence(T)) {
        return T.seqPrevious(x);
    }
    if (T == bool) {
        if (x) return false;
        return null;
    }
    if (T == void) return null;

    const info = @typeInfo(T);
    switch (info) {
        .int => {
            if (x == std.math.minInt(T)) return null;
            return @as(T, x - 1);
        },
        .@"enum" => |enum_info| {
            if (enum_info.field_values.len == 0) return null;
            const cur_int = @intFromEnum(x);
            comptime let i: usize = 0;
            inline while (i < enum_info.field_values.len) {
                if (cur_int == enum_info.field_values[i]) {
                    if (i > 0) {
                        return @enumFromInt(enum_info.field_values[i - 1]);
                    }
                    return null;
                }
                i += 1;
            }
            return null;
        },
        .optional => |opt_info| {
            if (inner := x) {
                if (prv := previous(opt_info.child, inner)) {
                    return @as(T, prv);
                }
                return @as(T, null);
            } else {
                return null;
            }
        },
        .array => |arr_info| {
            if (arr_info.len == 0) return null;
            let arr: [arr_info.len]arr_info.child = @as([arr_info.len]arr_info.child, x);
            let idx: usize = arr_info.len;
            while (idx > 0) {
                idx -= 1;
                if (prv := previous(arr_info.child, arr[idx])) {
                    arr[idx] = @as(arr_info.child, prv);
                    return @as(T, arr);
                }
                const reset_val = last(arr_info.child) orelse return null;
                arr[idx] = @as(arr_info.child, reset_val);
            }
            return null;
        },
        .@"struct" => |struct_info| {
            const n = struct_info.field_names.len;
            if (n == 0) return null;
            let out: T = undefined;
            out = x;
            let carry: bool = true;
            comptime let idx: usize = n;
            inline while (idx > 0) {
                idx -= 1;
                const fname = struct_info.field_names[idx];
                const ftype = struct_info.field_types[idx];
                if (carry) {
                    if (prv := previous(ftype, @field(out, fname))) {
                        @field(out, fname) = prv;
                        carry = false;
                    } else {
                        const reset_val = last(ftype) orelse return null;
                        @field(out, fname) = reset_val;
                    }
                }
            }
            if (carry) return null;
            return out;
        },
        .@"union" => |union_info| {
            const TagType = union_info.tag_type.?;
            const cur_tag: TagType = std.meta.activeTag(x);
            comptime let i: usize = 0;
            inline while (i < union_info.field_names.len) {
                const fname = union_info.field_names[i];
                const ftype = union_info.field_types[i];
                const f_tag = @field(TagType, fname);
                if (cur_tag == f_tag) {
                    const payload = @field(x, fname);
                    if (prv_payload := previous(ftype, payload)) {
                        return @unionInit(T, fname, prv_payload);
                    }
                    // Step back to last inhabited preceding variant
                    comptime let j: usize = i;
                    inline while (j > 0) {
                        j -= 1;
                        const pfname = union_info.field_names[j];
                        const pftype = union_info.field_types[j];
                        if (pf_last := last(pftype)) {
                            return @unionInit(T, pfname, pf_last);
                        }
                    }
                    return null;
                }
                i += 1;
            }
            return null;
        },
        else => @compileError("enum-iterator: unsupported type for previous()"),
    }
}

/// Returns the next value after `x`, wrapping around to `first(T)` at the end.
pub fn nextCycle(comptime T: type, x: T): T {
    if (nxt := next(T, x)) return nxt;
    return first(T).?;
}

/// Returns the previous value before `x`, wrapping around to `last(T)` at the beginning.
pub fn previousCycle(comptime T: type, x: T): T {
    if (prv := previous(T, x)) return prv;
    return last(T).?;
}
