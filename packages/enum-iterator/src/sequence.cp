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
    comptime {
        let acc: usize = 1;
        let i: usize = 0;
        while (i < exp) {
            acc = acc * base;
            i += 1;
        }
        return acc;
    }
}

/// Returns the total number of distinct values (cardinality) of finite type `T`.
pub fn cardinality(comptime T: type): usize {
    comptime {
        if (hasCustomSequence(T)) {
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
                return comptimePow(2, int_info.bits);
            },
            .@"enum" => |enum_info| {
                return enum_info.fields.len;
            },
            .optional => |opt_info| {
                return cardinality(opt_info.child) + 1;
            },
            .array => |arr_info| {
                return comptimePow(cardinality(arr_info.child), arr_info.len);
            },
            .@"struct" => |struct_info| {
                let prod: usize = 1;
                for (f of struct_info.fields) {
                    prod = prod * cardinality(f.type);
                }
                return prod;
            },
            .@"union" => |union_info| {
                if (union_info.tag_type == null) {
                    @compileError("enum-iterator: untagged unions are not supported");
                }
                let sum: usize = 0;
                for (f of union_info.fields) {
                    sum = sum + cardinality(f.type);
                }
                return sum;
            },
            else => @compileError("enum-iterator: unsupported type for Sequence"),
        }
    }
}

/// Returns the first value of type `T`, or `null` if `T` is uninhabited (cardinality 0).
pub fn first(comptime T: type): T? {
    if (hasCustomSequence(T)) {
        return T.seqFirst();
    }
    if (T == bool) return false;
    if (T == void) return {};

    const info = @typeInfo(T);
    switch (info) {
        .int => {
            return std.math.minInt(T);
        },
        .@"enum" => |enum_info| {
            if (enum_info.fields.len == 0) return null;
            return @enumFromInt(enum_info.fields[0].value);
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
            inline for (f of struct_info.fields) {
                const fv = first(f.type) orelse return null;
                @field(out, f.name) = fv;
            }
            return out;
        },
        .@"union" => |union_info| {
            inline for (f of union_info.fields) {
                if (fv := first(f.type)) {
                    return @unionInit(T, f.name, fv);
                }
            }
            return null;
        },
        else => @compileError("enum-iterator: unsupported type for first()"),
    }
}

/// Returns the last value of type `T`, or `null` if `T` is uninhabited (cardinality 0).
pub fn last(comptime T: type): T? {
    if (hasCustomSequence(T)) {
        return T.seqLast();
    }
    if (T == bool) return true;
    if (T == void) return {};

    const info = @typeInfo(T);
    switch (info) {
        .int => {
            return std.math.maxInt(T);
        },
        .@"enum" => |enum_info| {
            if (enum_info.fields.len == 0) return null;
            return @enumFromInt(enum_info.fields[enum_info.fields.len - 1].value);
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
            inline for (f of struct_info.fields) {
                const fv = last(f.type) orelse return null;
                @field(out, f.name) = fv;
            }
            return out;
        },
        .@"union" => |union_info| {
            const n = union_info.fields.len;
            comptime let idx: usize = n;
            inline while (idx > 0) {
                idx -= 1;
                const f = union_info.fields[idx];
                if (fv := last(f.type)) {
                    return @unionInit(T, f.name, fv);
                }
            }
            return null;
        },
        else => @compileError("enum-iterator: unsupported type for last()"),
    }
}

/// Returns the next value after `x` in sequence order, or `null` if `x` is the last value.
pub fn next(comptime T: type, x: T): T? {
    if (hasCustomSequence(T)) {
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
            if (enum_info.fields.len == 0) return null;
            const cur_int = @intFromEnum(x);
            comptime let i: usize = 0;
            inline for (f of enum_info.fields) {
                if (cur_int == f.value) {
                    if (i + 1 < enum_info.fields.len) {
                        return @enumFromInt(enum_info.fields[i + 1].value);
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
            const n = struct_info.fields.len;
            if (n == 0) return null;
            let out: T = undefined;
            out = x;
            let carry: bool = true;
            comptime let idx: usize = n;
            inline while (idx > 0) {
                idx -= 1;
                const f = struct_info.fields[idx];
                if (carry) {
                    if (nxt := next(f.type, @field(out, f.name))) {
                        @field(out, f.name) = nxt;
                        carry = false;
                    } else {
                        const reset_val = first(f.type) orelse return null;
                        @field(out, f.name) = reset_val;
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
            inline for (f of union_info.fields) {
                const f_tag = @field(TagType, f.name);
                if (cur_tag == f_tag) {
                    const payload = @field(x, f.name);
                    if (nxt_payload := next(f.type, payload)) {
                        return @unionInit(T, f.name, nxt_payload);
                    }
                    // Advance to first inhabited subsequent variant
                    comptime let j: usize = i + 1;
                    inline while (j < union_info.fields.len) {
                        const nf = union_info.fields[j];
                        if (nf_first := first(nf.type)) {
                            return @unionInit(T, nf.name, nf_first);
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
    if (hasCustomSequence(T)) {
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
            if (enum_info.fields.len == 0) return null;
            const cur_int = @intFromEnum(x);
            comptime let i: usize = 0;
            inline for (f of enum_info.fields) {
                if (cur_int == f.value) {
                    if (i > 0) {
                        return @enumFromInt(enum_info.fields[i - 1].value);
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
            const n = struct_info.fields.len;
            if (n == 0) return null;
            let out: T = undefined;
            out = x;
            let carry: bool = true;
            comptime let idx: usize = n;
            inline while (idx > 0) {
                idx -= 1;
                const f = struct_info.fields[idx];
                if (carry) {
                    if (prv := previous(f.type, @field(out, f.name))) {
                        @field(out, f.name) = prv;
                        carry = false;
                    } else {
                        const reset_val = last(f.type) orelse return null;
                        @field(out, f.name) = reset_val;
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
            inline for (f of union_info.fields) {
                const f_tag = @field(TagType, f.name);
                if (cur_tag == f_tag) {
                    const payload = @field(x, f.name);
                    if (prv_payload := previous(f.type, payload)) {
                        return @unionInit(T, f.name, prv_payload);
                    }
                    // Step back to last inhabited preceding variant
                    comptime let j: usize = i;
                    inline while (j > 0) {
                        j -= 1;
                        const pf = union_info.fields[j];
                        if (pf_last := last(pf.type)) {
                            return @unionInit(T, pf.name, pf_last);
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
