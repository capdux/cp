// Value arithmetic, comparison, indexing, slicing, concatenation, and unpacking operations.
// Ported from `minijinja@3.1.0/src/value/ops.rs`.

const std = @import("std");
import { OwnedBytes } from "cap:col";

import { bytesEq } from "cap:bin";
import { MjError, ErrorKind, Result } from "../error.cp";
import { cmpBytes, indexOfSlice, sliceUtf8Chars, UndefinedBehavior } from "../utils.cp";
import { Value, ValueKind, NumberKind, StringType, SeqData, MapData, MapEntry } from "./value_core.cp";

/// Coerces a numeric `Value` to `f64`, returning `null` if non-numeric.
pub fn asNumberF64(v: Value): f64? {
    return v.asF64();
}

/// Compares two `Value`s for ordering (`-1`, `0`, `1`).
/// Returns `null` if the two values are not comparable.
pub fn cmpValues(lhs: Value, rhs: Value): i8? {
    if (lhs.kind_val == ValueKind.Number && rhs.kind_val == ValueKind.Number) {
        if (lhs.num_kind == NumberKind.F64 || rhs.num_kind == NumberKind.F64) {
            const a = lhs.asF64() ?? return null;
            const b = rhs.asF64() ?? return null;
            if (std.math.isNan(a) || std.math.isNan(b)) return null;
            if (a < b) return -1;
            if (a > b) return 1;
            return 0;
        }
        if (ai := lhs.asI64()) {
            if (bi := rhs.asI64()) {
                if (ai < bi) return -1;
                if (ai > bi) return 1;
                return 0;
            }
        }
        if (au := lhs.asU64()) {
            if (bu := rhs.asU64()) {
                if (au < bu) return -1;
                if (au > bu) return 1;
                return 0;
            }
        }
        // Mixed signed/unsigned fallback
        const a = lhs.asF64() ?? return null;
        const b = rhs.asF64() ?? return null;
        if (a < b) return -1;
        if (a > b) return 1;
        return 0;
    }
    if (lhs.kind_val == ValueKind.Bool && rhs.kind_val == ValueKind.Bool) {
        if (lhs.bool_val == rhs.bool_val) return 0;
        return if (!lhs.bool_val && rhs.bool_val) -1 else 1;
    }
    if (lhs.kind_val == ValueKind.String && rhs.kind_val == ValueKind.String) {
        return cmpBytes(lhs.str_val, rhs.str_val);
    }
    if (lhs.kind_val == ValueKind.Bytes && rhs.kind_val == ValueKind.Bytes) {
        return cmpBytes(lhs.str_val, rhs.str_val);
    }
    if (lhs.kind_val == ValueKind.Seq && rhs.kind_val == ValueKind.Seq) {
        const sa = lhs.asSeqSlice() ?? return null;
        const sb = rhs.asSeqSlice() ?? return null;
        const min_len = if (sa.len < sb.len) sa.len else sb.len;
        let i: usize = 0;
        while (i < min_len) : (i += 1) {
            const c = cmpValues(sa[i], sb[i]) ?? return null;
            if (c != 0) return c;
        }
        if (sa.len < sb.len) return -1;
        if (sa.len > sb.len) return 1;
        return 0;
    }
    if (lhs.kind_val == ValueKind.None && rhs.kind_val == ValueKind.None) return 0;
    if (lhs.kind_val == ValueKind.Undefined && rhs.kind_val == ValueKind.Undefined) return 0;
    return null;
}

/// Evaluates `lhs == rhs` according to MiniJinja semantics.
pub fn opEq(lhs: Value, rhs: Value): bool {
    return lhs.basicEql(rhs);
}

/// Evaluates `lhs != rhs`.
pub fn opNe(lhs: Value, rhs: Value): bool {
    return !lhs.basicEql(rhs);
}

/// Evaluates `lhs < rhs`.
pub fn opLt(lhs: Value, rhs: Value): Result(bool) {
    if (c := cmpValues(lhs, rhs)) {
        return Result(bool){ .Ok = c < 0 };
    }
    return Result(bool){ .Err = MjError.invalidOperation("cannot compare values with '<'") };
}

/// Evaluates `lhs <= rhs`.
pub fn opLe(lhs: Value, rhs: Value): Result(bool) {
    if (c := cmpValues(lhs, rhs)) {
        return Result(bool){ .Ok = c <= 0 };
    }
    return Result(bool){ .Err = MjError.invalidOperation("cannot compare values with '<='") };
}

/// Evaluates `lhs > rhs`.
pub fn opGt(lhs: Value, rhs: Value): Result(bool) {
    if (c := cmpValues(lhs, rhs)) {
        return Result(bool){ .Ok = c > 0 };
    }
    return Result(bool){ .Err = MjError.invalidOperation("cannot compare values with '>'") };
}

/// Evaluates `lhs >= rhs`.
pub fn opGe(lhs: Value, rhs: Value): Result(bool) {
    if (c := cmpValues(lhs, rhs)) {
        return Result(bool){ .Ok = c >= 0 };
    }
    return Result(bool){ .Err = MjError.invalidOperation("cannot compare values with '>='") };
}

/// Evaluates unary negation (`-v`).
pub fn opNeg(v: Value): Result(Value) {
    if (v.kind_val != ValueKind.Number) {
        return Result(Value){ .Err = MjError.invalidOperation("cannot negate non-number") };
    }
    switch (v.num_kind) {
        .I64 => {
            if (v.i64_val == -9223372036854775807 - 1) {
                return Result(Value){ .Err = MjError.invalidOperation("integer overflow on negation") };
            }
            return Result(Value){ .Ok = Value.fromI64(-v.i64_val) };
        },
        .U64 => {
            if (v.u64_val == 0) return Result(Value){ .Ok = Value.fromI64(0) };
            if (v.u64_val <= 9223372036854775808) {
                if (v.u64_val == 9223372036854775808) {
                    return Result(Value){ .Ok = Value.fromI64(-9223372036854775807 - 1) };
                }
                return Result(Value){ .Ok = Value.fromI64(-(v.u64_val as i64)) };
            }
            return Result(Value){ .Err = MjError.invalidOperation("integer overflow on negation") };
        },
        .F64 => return Result(Value){ .Ok = Value.fromF64(-v.f64_val) },
    }
}

/// Evaluates `lhs + rhs` (numeric addition, string concatenation, or sequence concatenation).
pub fn opAdd(alloc: std.mem.Allocator, lhs: Value, rhs: Value): Result(Value) {
    if (lhs.kind_val == ValueKind.Number && rhs.kind_val == ValueKind.Number) {
        if (lhs.num_kind == NumberKind.F64 || rhs.num_kind == NumberKind.F64) {
            const a = lhs.asF64() ?? return Result(Value){ .Err = MjError.invalidOperation("invalid float operand") };
            const b = rhs.asF64() ?? return Result(Value){ .Err = MjError.invalidOperation("invalid float operand") };
            return Result(Value){ .Ok = Value.fromF64(a + b) };
        }
        if (ai := lhs.asI64()) {
            if (bi := rhs.asI64()) {
                const res = @addWithOverflow(ai, bi);
                if (res[1] != 0) {
                    return Result(Value){ .Err = MjError.invalidOperation("integer overflow on addition") };
                }
                return Result(Value){ .Ok = Value.fromI64(res[0]) };
            }
        }
        const a = lhs.asF64() ?? return Result(Value){ .Err = MjError.invalidOperation("invalid numeric operand") };
        const b = rhs.asF64() ?? return Result(Value){ .Err = MjError.invalidOperation("invalid numeric operand") };
        return Result(Value){ .Ok = Value.fromF64(a + b) };
    }
    if (lhs.kind_val == ValueKind.String && rhs.kind_val == ValueKind.String) {
        let buf = OwnedBytes.init(alloc);
        buf.appendSlice(lhs.str_val) catch {
            buf.deinit();
            return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
        };
        buf.appendSlice(rhs.str_val) catch {
            buf.deinit();
            return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
        };
        const owned = buf.toOwnedSlice() catch {
            buf.deinit();
            return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
        };
        if (lhs.isSafe() && rhs.isSafe()) {
            return Result(Value){ .Ok = Value.fromSafeStrTake(owned) };
        }
        return Result(Value){ .Ok = Value.fromStrTake(owned) };
    }
    if (lhs.kind_val == ValueKind.Seq && rhs.kind_val == ValueKind.Seq) {
        const new_seq = SeqData.create(alloc) catch {
            return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
        };
        if (sa := lhs.asSeqSlice()) {
            let i: usize = 0;
            while (i < sa.len) : (i += 1) {
                const c = sa[i].clone(alloc) catch {
                    unsafe {
                        new_seq.deinit(alloc);
                        unsafe { alloc.destroy(new_seq); }
                    }
                    return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                };
                unsafe {
                    new_seq.push(alloc, c) catch {
                        new_seq.deinit(alloc);
                        unsafe { alloc.destroy(new_seq); }
                        return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                    };
                }
            }
        }
        if (sb := rhs.asSeqSlice()) {
            let i: usize = 0;
            while (i < sb.len) : (i += 1) {
                const c = sb[i].clone(alloc) catch {
                    unsafe {
                        new_seq.deinit(alloc);
                        unsafe { alloc.destroy(new_seq); }
                    }
                    return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                };
                unsafe {
                    new_seq.push(alloc, c) catch {
                        new_seq.deinit(alloc);
                        unsafe { alloc.destroy(new_seq); }
                        return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                    };
                }
            }
        }
        return Result(Value){ .Ok = Value.fromSeqPtr(new_seq) };
    }
    return Result(Value){ .Err = MjError.invalidOperation("failed to add values") };
}

/// Evaluates `lhs - rhs`.
pub fn opSub(lhs: Value, rhs: Value): Result(Value) {
    if (lhs.kind_val != ValueKind.Number || rhs.kind_val != ValueKind.Number) {
        return Result(Value){ .Err = MjError.invalidOperation("cannot subtract non-numbers") };
    }
    if (lhs.num_kind == NumberKind.F64 || rhs.num_kind == NumberKind.F64) {
        const a = lhs.asF64() ?? return Result(Value){ .Err = MjError.invalidOperation("invalid float operand") };
        const b = rhs.asF64() ?? return Result(Value){ .Err = MjError.invalidOperation("invalid float operand") };
        return Result(Value){ .Ok = Value.fromF64(a - b) };
    }
    if (ai := lhs.asI64()) {
        if (bi := rhs.asI64()) {
            const res = @subWithOverflow(ai, bi);
            if (res[1] != 0) {
                return Result(Value){ .Err = MjError.invalidOperation("integer overflow on subtraction") };
            }
            return Result(Value){ .Ok = Value.fromI64(res[0]) };
        }
    }
    const a = lhs.asF64() ?? return Result(Value){ .Err = MjError.invalidOperation("invalid numeric operand") };
    const b = rhs.asF64() ?? return Result(Value){ .Err = MjError.invalidOperation("invalid numeric operand") };
    return Result(Value){ .Ok = Value.fromF64(a - b) };
}

/// Evaluates `lhs * rhs` (numeric multiplication, string repetition, or sequence repetition).
pub fn opMul(alloc: std.mem.Allocator, lhs: Value, rhs: Value): Result(Value) {
    if (lhs.kind_val == ValueKind.Number && rhs.kind_val == ValueKind.Number) {
        if (lhs.num_kind == NumberKind.F64 || rhs.num_kind == NumberKind.F64) {
            const a = lhs.asF64() ?? return Result(Value){ .Err = MjError.invalidOperation("invalid float operand") };
            const b = rhs.asF64() ?? return Result(Value){ .Err = MjError.invalidOperation("invalid float operand") };
            return Result(Value){ .Ok = Value.fromF64(a * b) };
        }
        if (ai := lhs.asI64()) {
            if (bi := rhs.asI64()) {
                const res = @mulWithOverflow(ai, bi);
                if (res[1] != 0) {
                    return Result(Value){ .Err = MjError.invalidOperation("integer overflow on multiplication") };
                }
                return Result(Value){ .Ok = Value.fromI64(res[0]) };
            }
        }
        const a = lhs.asF64() ?? return Result(Value){ .Err = MjError.invalidOperation("invalid numeric operand") };
        const b = rhs.asF64() ?? return Result(Value){ .Err = MjError.invalidOperation("invalid numeric operand") };
        return Result(Value){ .Ok = Value.fromF64(a * b) };
    }
    // String repetition: "ab" * 3 or 3 * "ab"
    if (lhs.kind_val == ValueKind.String && rhs.isInteger()) {
        return repeatStringVal(alloc, lhs, rhs.asI64() ?? 0);
    }
    if (lhs.isInteger() && rhs.kind_val == ValueKind.String) {
        return repeatStringVal(alloc, rhs, lhs.asI64() ?? 0);
    }
    // Sequence repetition: [1, 2] * 3 or 3 * [1, 2]
    if (lhs.kind_val == ValueKind.Seq && rhs.isInteger()) {
        return repeatSeqVal(alloc, lhs, rhs.asI64() ?? 0);
    }
    if (lhs.isInteger() && rhs.kind_val == ValueKind.Seq) {
        return repeatSeqVal(alloc, rhs, lhs.asI64() ?? 0);
    }
    return Result(Value){ .Err = MjError.invalidOperation("failed to multiply values") };
}

fn repeatStringVal(alloc: std.mem.Allocator, sv: Value, count: i64): Result(Value) {
    if (count <= 0 || sv.str_val.len == 0) {
        const empty = unsafe { alloc.dupe(u8, "") } catch {
            return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
        };
        return Result(Value){ .Ok = if (sv.isSafe()) Value.fromSafeStrTake(empty) else Value.fromStrTake(empty) };
    }
    const n = usize(count);
    let buf = OwnedBytes.init(alloc);
    let i: usize = 0;
    while (i < n) : (i += 1) {
        buf.appendSlice(sv.str_val) catch {
            buf.deinit();
            return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
        };
    }
    const owned = buf.toOwnedSlice() catch {
        buf.deinit();
        return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
    };
    return Result(Value){ .Ok = if (sv.isSafe()) Value.fromSafeStrTake(owned) else Value.fromStrTake(owned) };
}

fn repeatSeqVal(alloc: std.mem.Allocator, seqv: Value, count: i64): Result(Value) {
    const new_seq = SeqData.create(alloc) catch {
        return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
    };
    if (count <= 0) return Result(Value){ .Ok = Value.fromSeqPtr(new_seq) };
    const src = seqv.asSeqSlice() ?? return Result(Value){ .Ok = Value.fromSeqPtr(new_seq) };
    const n = usize(count);
    let r: usize = 0;
    while (r < n) : (r += 1) {
        let i: usize = 0;
        while (i < src.len) : (i += 1) {
            const c = src[i].clone(alloc) catch {
                unsafe {
                    new_seq.deinit(alloc);
                    unsafe { alloc.destroy(new_seq); }
                }
                return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
            };
            unsafe {
                new_seq.push(alloc, c) catch {
                    new_seq.deinit(alloc);
                    unsafe { alloc.destroy(new_seq); }
                    return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                };
            }
        }
    }
    return Result(Value){ .Ok = Value.fromSeqPtr(new_seq) };
}

/// Evaluates floating-point division `lhs / rhs` (always returns `f64`, matching Jinja2).
pub fn opDiv(lhs: Value, rhs: Value): Result(Value) {
    if (lhs.kind_val != ValueKind.Number || rhs.kind_val != ValueKind.Number) {
        return Result(Value){ .Err = MjError.invalidOperation("cannot divide non-numbers") };
    }
    const a = lhs.asF64() ?? return Result(Value){ .Err = MjError.invalidOperation("invalid dividend") };
    const b = rhs.asF64() ?? return Result(Value){ .Err = MjError.invalidOperation("invalid divisor") };
    if (b == 0.0) {
        return Result(Value){ .Err = MjError.invalidOperation("division by zero") };
    }
    return Result(Value){ .Ok = Value.fromF64(a / b) };
}

/// Evaluates floor/integer division `lhs // rhs`.
pub fn opIntDiv(lhs: Value, rhs: Value): Result(Value) {
    if (lhs.kind_val != ValueKind.Number || rhs.kind_val != ValueKind.Number) {
        return Result(Value){ .Err = MjError.invalidOperation("cannot integer-divide non-numbers") };
    }
    if (lhs.num_kind == NumberKind.F64 || rhs.num_kind == NumberKind.F64) {
        const a = lhs.asF64() ?? return Result(Value){ .Err = MjError.invalidOperation("invalid dividend") };
        const b = rhs.asF64() ?? return Result(Value){ .Err = MjError.invalidOperation("invalid divisor") };
        if (b == 0.0) {
            return Result(Value){ .Err = MjError.invalidOperation("division by zero") };
        }
        return Result(Value){ .Ok = Value.fromF64(@floor(a / b)) };
    }
    if (ai := lhs.asI64()) {
        if (bi := rhs.asI64()) {
            if (bi == 0) {
                return Result(Value){ .Err = MjError.invalidOperation("division by zero") };
            }
            return Result(Value){ .Ok = Value.fromI64(@divFloor(ai, bi)) };
        }
    }
    return Result(Value){ .Err = MjError.invalidOperation("integer division failed") };
}

/// Evaluates remainder `lhs % rhs`.
pub fn opRem(lhs: Value, rhs: Value): Result(Value) {
    if (lhs.kind_val != ValueKind.Number || rhs.kind_val != ValueKind.Number) {
        return Result(Value){ .Err = MjError.invalidOperation("cannot compute remainder of non-numbers") };
    }
    if (lhs.num_kind == NumberKind.F64 || rhs.num_kind == NumberKind.F64) {
        const a = lhs.asF64() ?? return Result(Value){ .Err = MjError.invalidOperation("invalid dividend") };
        const b = rhs.asF64() ?? return Result(Value){ .Err = MjError.invalidOperation("invalid divisor") };
        if (b == 0.0) {
            return Result(Value){ .Err = MjError.invalidOperation("division by zero") };
        }
        return Result(Value){ .Ok = Value.fromF64(@mod(a, b)) };
    }
    if (ai := lhs.asI64()) {
        if (bi := rhs.asI64()) {
            if (bi == 0) {
                return Result(Value){ .Err = MjError.invalidOperation("division by zero") };
            }
            return Result(Value){ .Ok = Value.fromI64(@mod(ai, bi)) };
        }
    }
    return Result(Value){ .Err = MjError.invalidOperation("remainder failed") };
}

/// Evaluates exponentiation `lhs ** rhs`.
pub fn opPow(lhs: Value, rhs: Value): Result(Value) {
    if (lhs.kind_val != ValueKind.Number || rhs.kind_val != ValueKind.Number) {
        return Result(Value){ .Err = MjError.invalidOperation("cannot exponentiate non-numbers") };
    }
    if (lhs.isInteger() && rhs.isInteger()) {
        const base = lhs.asI64() ?? 0;
        const exp = rhs.asI64() ?? 0;
        if (exp >= 0 && exp <= 62) {
            let result: i64 = 1;
            let b: i64 = base;
            let e: u64 = exp as u64;
            let overflow = false;
            while (e > 0) {
                if ((e & 1) != 0) {
                    const m = @mulWithOverflow(result, b);
                    if (m[1] != 0) {
                        overflow = true;
                        break;
                    }
                    result = m[0];
                }
                e >>= 1;
                if (e > 0) {
                    const sq = @mulWithOverflow(b, b);
                    if (sq[1] != 0) {
                        overflow = true;
                        break;
                    }
                    b = sq[0];
                }
            }
            if (!overflow) {
                return Result(Value){ .Ok = Value.fromI64(result) };
            }
        }
    }
    const a = lhs.asF64() ?? return Result(Value){ .Err = MjError.invalidOperation("invalid base") };
    const b = rhs.asF64() ?? return Result(Value){ .Err = MjError.invalidOperation("invalid exponent") };
    return Result(Value){ .Ok = Value.fromF64(std.math.pow(f64, a, b)) };
}

/// Evaluates `lhs ~ rhs` (Jinja2 string concatenation coercing both sides to string).
pub fn opStringConcat(alloc: std.mem.Allocator, lhs: Value, rhs: Value): Result(Value) {
    let buf = OwnedBytes.init(alloc);
    appendSimpleString(alloc, *buf, lhs) catch {
        buf.deinit();
        return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
    };
    appendSimpleString(alloc, *buf, rhs) catch {
        buf.deinit();
        return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
    };
    const owned = buf.toOwnedSlice() catch {
        buf.deinit();
        return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
    };
    if (lhs.isSafe() && rhs.isSafe()) {
        return Result(Value){ .Ok = Value.fromSafeStrTake(owned) };
    }
    return Result(Value){ .Ok = Value.fromStrTake(owned) };
}

/// Appends a plain string representation of `v` into `buf` (used by `~` and string coercion).
pub fn appendSimpleString(alloc: std.mem.Allocator, buf: *std.ArrayListUnmanaged(u8), v: Value)! {
    switch (v.kind_val) {
        .Undefined => {},
        .None => buf.appendSlice(alloc, "none")?,
        .Bool => buf.appendSlice(alloc, if (v.bool_val) "true" else "false")?,
        .Number => {
            switch (v.num_kind) {
                .I64 => {
                    const s = std.fmt.allocPrint(alloc, "{d}", .{v.i64_val})?;
                    defer { unsafe { alloc.free(s); } }
                    buf.appendSlice(alloc, s)?;
                },
                .U64 => {
                    const s = std.fmt.allocPrint(alloc, "{d}", .{v.u64_val})?;
                    defer { unsafe { alloc.free(s); } }
                    buf.appendSlice(alloc, s)?;
                },
                .F64 => {
                    const s = std.fmt.allocPrint(alloc, "{d}", .{v.f64_val})?;
                    defer { unsafe { alloc.free(s); } }
                    buf.appendSlice(alloc, s)?;
                    let has_dot = false;
                    let i: usize = 0;
                    while (i < s.len) : (i += 1) {
                        if (s[i] == '.' || s[i] == 'e' || s[i] == 'E') {
                            has_dot = true;
                            break;
                        }
                    }
                    if (!has_dot) buf.appendSlice(alloc, ".0")?;
                },
            }
        },
        .String, .Bytes => buf.appendSlice(alloc, v.str_val)?,
        .Seq => {
            buf.append(alloc, '[')?;
            if (items := v.asSeqSlice()) {
                let i: usize = 0;
                while (i < items.len) : (i += 1) {
                    if (i > 0) buf.appendSlice(alloc, ", ")?;
                    appendReprString(alloc, buf, items[i])?;
                }
            }
            buf.append(alloc, ']')?;
        },
        .Map => {
            buf.append(alloc, '{')?;
            if (entries := v.asMapEntries()) {
                let i: usize = 0;
                while (i < entries.len) : (i += 1) {
                    if (i > 0) buf.appendSlice(alloc, ", ")?;
                    appendReprString(alloc, buf, entries[i].key)?;
                    buf.appendSlice(alloc, ": ")?;
                    appendReprString(alloc, buf, entries[i].val)?;
                }
            }
            buf.append(alloc, '}')?;
        },
        .Object => {
            buf.append(alloc, '<')?;
            buf.appendSlice(alloc, v.obj_kind.name())?;
            buf.append(alloc, '>')?;
        },
    }
}

/// Appends a debug/repr-quoted representation of `v` into `buf` (strings wrapped in `"..."`).
pub fn appendReprString(alloc: std.mem.Allocator, buf: *std.ArrayListUnmanaged(u8), v: Value)! {
    if (v.kind_val == ValueKind.String) {
        buf.append(alloc, '"')?;
        let i: usize = 0;
        while (i < v.str_val.len) : (i += 1) {
            const b = v.str_val[i];
            switch (b) {
                '"' => buf.appendSlice(alloc, "\\\"")?,
                '\\' => buf.appendSlice(alloc, "\\\\")?,
                '\n' => buf.appendSlice(alloc, "\\n")?,
                '\r' => buf.appendSlice(alloc, "\\r")?,
                '\t' => buf.appendSlice(alloc, "\\t")?,
                else => buf.append(alloc, b)?,
            }
        }
        buf.append(alloc, '"')?;
        return;
    }
    if (v.kind_val == ValueKind.Undefined) {
        buf.appendSlice(alloc, "undefined")?;
        return;
    }
    appendSimpleString(alloc, buf, v)?;
}

/// Evaluates `needle in haystack` containment test.
pub fn opContains(haystack: Value, needle: Value): Result(bool) {
    switch (haystack.kind_val) {
        .String => {
            if (ns := needle.asStr()) {
                return Result(bool){ .Ok = indexOfSlice(haystack.str_val, ns) != null };
            }
            return Result(bool){ .Err = MjError.invalidOperation("in operator on string requires string needle") };
        },
        .Seq => {
            const items = haystack.asSeqSlice() ?? return Result(bool){ .Ok = false };
            let i: usize = 0;
            while (i < items.len) : (i += 1) {
                if (items[i].basicEql(needle)) return Result(bool){ .Ok = true };
            }
            return Result(bool){ .Ok = false };
        },
        .Map => {
            const entries = haystack.asMapEntries() ?? return Result(bool){ .Ok = false };
            let i: usize = 0;
            while (i < entries.len) : (i += 1) {
                if (entries[i].key.basicEql(needle)) return Result(bool){ .Ok = true };
            }
            return Result(bool){ .Ok = false };
        },
        .Undefined => return Result(bool){ .Ok = false },
        else => return Result(bool){ .Err = MjError.invalidOperation("cannot perform containment check on value") },
    }
}

/// Looks up `container[key]` (returns cloned owned `Value`, or `Undefined` when missing).
pub fn opGetItem(
    alloc: std.mem.Allocator,
    container: Value,
    key: Value,
    undef_behavior: UndefinedBehavior,
): Result(Value) {
    switch (container.kind_val) {
        .Undefined => {
            if (undef_behavior.allowsChaining() || container.isSilentUndefined()) {
                return Result(Value){ .Ok = Value.silentUndefined() };
            }
            return Result(Value){ .Err = MjError.undefinedError("cannot index into undefined value") };
        },
        .Map => {
            if (container.map_ptr != null) {
                unsafe {
                    if (found := container.map_ptr.?.get(key)) {
                        const cloned = found.clone(alloc) catch {
                            return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                        };
                        return Result(Value){ .Ok = cloned };
                    }
                }
            }
            return Result(Value){ .Ok = Value.undefinedVal() };
        },
        .Seq => {
            const items = container.asSeqSlice() ?? return Result(Value){ .Ok = Value.undefinedVal() };
            const idx_i64 = key.asI64() ?? return Result(Value){ .Ok = Value.undefinedVal() };
            const len_i64: i64 = items.len as i64;
            let norm = idx_i64;
            if (norm < 0) norm += len_i64;
            if (norm < 0 || norm >= len_i64) {
                return Result(Value){ .Ok = Value.undefinedVal() };
            }
            const cloned = items[usize(norm)].clone(alloc) catch {
                return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
            };
            return Result(Value){ .Ok = cloned };
        },
        .String => {
            const idx_i64 = key.asI64() ?? return Result(Value){ .Ok = Value.undefinedVal() };
            const sliced = sliceUtf8Chars(alloc, container.str_val, idx_i64, if (idx_i64 == -1) null else idx_i64 + 1, 1) catch {
                return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
            };
            if (sliced.len == 0) {
                unsafe { alloc.free(sliced); }
                return Result(Value){ .Ok = Value.undefinedVal() };
            }
            return Result(Value){ .Ok = Value.fromStrTake(sliced) };
        },
        else => return Result(Value){ .Ok = Value.undefinedVal() },
    }
}

/// Looks up `container.attr` (for maps and sequences; objects are handled by `ObjectStore`).
pub fn opGetAttr(
    alloc: std.mem.Allocator,
    container: Value,
    attr: []const u8,
    undef_behavior: UndefinedBehavior,
): Result(Value) {
    if (container.kind_val == ValueKind.Undefined) {
        if (undef_behavior.allowsChaining() || container.isSilentUndefined()) {
            return Result(Value){ .Ok = Value.silentUndefined() };
        }
        return Result(Value){ .Err = MjError.undefinedError("cannot access attribute on undefined value") };
    }
    if (container.kind_val == ValueKind.Map) {
        if (container.map_ptr != null) {
            unsafe {
                if (found := container.map_ptr.?.getStr(attr)) {
                    const cloned = found.clone(alloc) catch {
                        return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                    };
                    return Result(Value){ .Ok = cloned };
                }
            }
        }
        return Result(Value){ .Ok = Value.undefinedVal() };
    }
    return Result(Value){ .Ok = Value.undefinedVal() };
}

/// Evaluates `val[start:stop:step]` slicing on sequences and strings.
pub fn opSlice(
    alloc: std.mem.Allocator,
    val: Value,
    start_val: Value,
    stop_val: Value,
    step_val: Value,
): Result(Value) {
    const start_opt: i64? = if (start_val.isNone() || start_val.isUndefined()) null else start_val.asI64();
    const stop_opt: i64? = if (stop_val.isNone() || stop_val.isUndefined()) null else stop_val.asI64();
    const step_opt: i64? = if (step_val.isNone() || step_val.isUndefined()) null else step_val.asI64();
    const step: i64 = step_opt ?? 1;
    if (step == 0) {
        return Result(Value){ .Err = MjError.invalidOperation("slice step cannot be zero") };
    }

    if (val.kind_val == ValueKind.String) {
        const sliced = sliceUtf8Chars(alloc, val.str_val, start_opt, stop_opt, step_opt) catch {
            return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
        };
        return Result(Value){ .Ok = if (val.isSafe()) Value.fromSafeStrTake(sliced) else Value.fromStrTake(sliced) };
    }

    if (val.kind_val == ValueKind.Seq) {
        const items = val.asSeqSlice() ?? return Result(Value){ .Err = MjError.invalidOperation("cannot slice empty sequence") };
        const new_seq = SeqData.create(alloc) catch {
            return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
        };
        const len_i64: i64 = items.len as i64;
        if (step > 0) {
            let st: i64 = start_opt ?? 0;
            let en: i64 = stop_opt ?? len_i64;
            if (st < 0) st += len_i64;
            if (en < 0) en += len_i64;
            if (st < 0) st = 0;
            if (en > len_i64) en = len_i64;
            let idx = st;
            while (idx < en) : (idx += step) {
                const c = items[usize(idx)].clone(alloc) catch {
                    unsafe {
                        new_seq.deinit(alloc);
                        unsafe { alloc.destroy(new_seq); }
                    }
                    return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                };
                unsafe {
                    new_seq.push(alloc, c) catch {
                        new_seq.deinit(alloc);
                        unsafe { alloc.destroy(new_seq); }
                        return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                    };
                }
            }
        } else {
            let st: i64 = start_opt ?? (len_i64 - 1);
            let en: i64 = stop_opt ?? -1;
            if (start_opt != null && st < 0) st += len_i64;
            if (stop_opt != null && en < 0) en += len_i64;
            if (st >= len_i64) st = len_i64 - 1;
            if (en < -1) en = -1;
            let idx = st;
            while (idx > en && idx >= 0) : (idx += step) {
                const c = items[usize(idx)].clone(alloc) catch {
                    unsafe {
                        new_seq.deinit(alloc);
                        unsafe { alloc.destroy(new_seq); }
                    }
                    return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                };
                unsafe {
                    new_seq.push(alloc, c) catch {
                        new_seq.deinit(alloc);
                        unsafe { alloc.destroy(new_seq); }
                        return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                    };
                }
            }
        }
        return Result(Value){ .Ok = Value.fromSeqPtr(new_seq) };
    }

    return Result(Value){ .Err = MjError.invalidOperation("value cannot be sliced") };
}

/// Converts a `Value` to an owned string slice using `appendSimpleString`.
pub fn coerceToStringAlloc(alloc: std.mem.Allocator, v: Value): ([]u8)! {
    let buf = OwnedBytes.init(alloc);
    appendSimpleString(alloc, *buf, v)?;
    return buf.toOwnedSlice();
}
