// Pure scalar & component-wise constant evaluation operations for Naga IR.
// Ported from `naga-31.0.1/src/proc/constant_evaluator.rs`.

const std = @import("std");
import { Scalar, ScalarKind } from "./ir_types.cp";
import {
    Literal,
    UnaryOperator,
    BinaryOperator,
    MathFunction,
    RelationalFunction,
} from "./ir_expr.cp";

/// Error set for scalar constant evaluation operations.
pub err ConstEvalOpErr {
    Overflow,
    DivisionByZero,
    RemainderByZero,
    ShiftOverflow,
    InvalidCast,
    InvalidBitcast,
    NonFiniteFloat,
    InvalidMathArg,
    UnsupportedOp,
}

/// Evaluates a `UnaryOperator` on a scalar `Literal`.
pub fn evalUnaryLiteral(op: UnaryOperator, lit: Literal): Literal! {
    return switch (op) {
        .Negate => switch (lit) {
            .F64(v) => .F64(-v),
            .F32(v) => .F32(-v),
            .F16(v) => .F16(-v),
            .AbstractFloat(v) => .AbstractFloat(-v),
            .I32(v) => if (v == std.math.minInt(i32)) return error.Overflow else .I32(-v),
            .I64(v) => if (v == std.math.minInt(i64)) return error.Overflow else .I64(-v),
            .I16(v) => if (v == std.math.minInt(i16)) return error.Overflow else .I16(-v),
            .AbstractInt(v) => if (v == std.math.minInt(i64)) return error.Overflow else .AbstractInt(-v),
            else => return error.UnsupportedOp,
        },
        .LogicalNot => switch (lit) {
            .Bool(v) => .Bool(!v),
            else => return error.UnsupportedOp,
        },
        .BitwiseNot => switch (lit) {
            .I32(v) => .I32(~v),
            .U32(v) => .U32(~v),
            .I64(v) => .I64(~v),
            .U64(v) => .U64(~v),
            .I16(v) => .I16(~v),
            .U16(v) => .U16(~v),
            .AbstractInt(v) => .AbstractInt(~v),
            else => return error.UnsupportedOp,
        },
    };
}

/// Evaluates a `BinaryOperator` on two matching scalar `Literal`s.
pub fn evalBinaryLiteral(op: BinaryOperator, left: Literal, right: Literal): Literal! {
    return switch (op) {
        .Add => try evalAdd(left, right),
        .Subtract => try evalSub(left, right),
        .Multiply => try evalMul(left, right),
        .Divide => try evalDiv(left, right),
        .Modulo => try evalMod(left, right),
        .Equal => .Bool(try evalEq(left, right)),
        .NotEqual => .Bool(!(try evalEq(left, right))),
        .Less => .Bool(try evalLt(left, right)),
        .LessEqual => .Bool(!(try evalLt(right, left))),
        .Greater => .Bool(try evalLt(right, left)),
        .GreaterEqual => .Bool(!(try evalLt(left, right))),
        .And => try evalBitAnd(left, right),
        .ExclusiveOr => try evalBitXor(left, right),
        .InclusiveOr => try evalBitOr(left, right),
        .LogicalAnd => switch (left) {
            .Bool(a) => switch (right) {
                .Bool(b) => .Bool(a && b),
                else => return error.UnsupportedOp,
            },
            else => return error.UnsupportedOp,
        },
        .LogicalOr => switch (left) {
            .Bool(a) => switch (right) {
                .Bool(b) => .Bool(a || b),
                else => return error.UnsupportedOp,
            },
            else => return error.UnsupportedOp,
        },
        .ShiftLeft => try evalShl(left, right),
        .ShiftRight => try evalShr(left, right),
    };
}

fn checkFiniteF64(v: f64): f64! {
    if (!std.math.isFinite(v)) {
        return error.NonFiniteFloat;
    }
    return v;
}

fn checkFiniteF32(v: f32): f32! {
    if (!std.math.isFinite(v)) {
        return error.NonFiniteFloat;
    }
    return v;
}

fn evalAdd(left: Literal, right: Literal): Literal! {
    return switch (left) {
        .I32(a) => switch (right) {
            .I32(b) => .I32(std.math.add(i32, a, b) catch return error.Overflow),
            else => return error.UnsupportedOp,
        },
        .U32(a) => switch (right) {
            .U32(b) => .U32(std.math.add(u32, a, b) catch return error.Overflow),
            else => return error.UnsupportedOp,
        },
        .I64(a) => switch (right) {
            .I64(b) => .I64(std.math.add(i64, a, b) catch return error.Overflow),
            else => return error.UnsupportedOp,
        },
        .U64(a) => switch (right) {
            .U64(b) => .U64(std.math.add(u64, a, b) catch return error.Overflow),
            else => return error.UnsupportedOp,
        },
        .AbstractInt(a) => switch (right) {
            .AbstractInt(b) => .AbstractInt(std.math.add(i64, a, b) catch return error.Overflow),
            else => return error.UnsupportedOp,
        },
        .F32(a) => switch (right) {
            .F32(b) => .F32(try checkFiniteF32(a + b)),
            else => return error.UnsupportedOp,
        },
        .F64(a) => switch (right) {
            .F64(b) => .F64(try checkFiniteF64(a + b)),
            else => return error.UnsupportedOp,
        },
        .F16(a) => switch (right) {
            .F16(b) => blk: {
                const res: f16 = a + b;
                if (!std.math.isFinite(f32(res))) return error.NonFiniteFloat;
                break :blk .F16(res);
            },
            else => return error.UnsupportedOp,
        },
        .AbstractFloat(a) => switch (right) {
            .AbstractFloat(b) => .AbstractFloat(try checkFiniteF64(a + b)),
            else => return error.UnsupportedOp,
        },
        else => return error.UnsupportedOp,
    };
}

fn evalSub(left: Literal, right: Literal): Literal! {
    return switch (left) {
        .I32(a) => switch (right) {
            .I32(b) => .I32(std.math.sub(i32, a, b) catch return error.Overflow),
            else => return error.UnsupportedOp,
        },
        .U32(a) => switch (right) {
            .U32(b) => .U32(std.math.sub(u32, a, b) catch return error.Overflow),
            else => return error.UnsupportedOp,
        },
        .I64(a) => switch (right) {
            .I64(b) => .I64(std.math.sub(i64, a, b) catch return error.Overflow),
            else => return error.UnsupportedOp,
        },
        .U64(a) => switch (right) {
            .U64(b) => .U64(std.math.sub(u64, a, b) catch return error.Overflow),
            else => return error.UnsupportedOp,
        },
        .AbstractInt(a) => switch (right) {
            .AbstractInt(b) => .AbstractInt(std.math.sub(i64, a, b) catch return error.Overflow),
            else => return error.UnsupportedOp,
        },
        .F32(a) => switch (right) {
            .F32(b) => .F32(try checkFiniteF32(a - b)),
            else => return error.UnsupportedOp,
        },
        .F64(a) => switch (right) {
            .F64(b) => .F64(try checkFiniteF64(a - b)),
            else => return error.UnsupportedOp,
        },
        .F16(a) => switch (right) {
            .F16(b) => blk: {
                const res: f16 = a - b;
                if (!std.math.isFinite(f32(res))) return error.NonFiniteFloat;
                break :blk .F16(res);
            },
            else => return error.UnsupportedOp,
        },
        .AbstractFloat(a) => switch (right) {
            .AbstractFloat(b) => .AbstractFloat(try checkFiniteF64(a - b)),
            else => return error.UnsupportedOp,
        },
        else => return error.UnsupportedOp,
    };
}

fn evalMul(left: Literal, right: Literal): Literal! {
    return switch (left) {
        .I32(a) => switch (right) {
            .I32(b) => .I32(std.math.mul(i32, a, b) catch return error.Overflow),
            else => return error.UnsupportedOp,
        },
        .U32(a) => switch (right) {
            .U32(b) => .U32(std.math.mul(u32, a, b) catch return error.Overflow),
            else => return error.UnsupportedOp,
        },
        .I64(a) => switch (right) {
            .I64(b) => .I64(std.math.mul(i64, a, b) catch return error.Overflow),
            else => return error.UnsupportedOp,
        },
        .U64(a) => switch (right) {
            .U64(b) => .U64(std.math.mul(u64, a, b) catch return error.Overflow),
            else => return error.UnsupportedOp,
        },
        .AbstractInt(a) => switch (right) {
            .AbstractInt(b) => .AbstractInt(std.math.mul(i64, a, b) catch return error.Overflow),
            else => return error.UnsupportedOp,
        },
        .F32(a) => switch (right) {
            .F32(b) => .F32(try checkFiniteF32(a * b)),
            else => return error.UnsupportedOp,
        },
        .F64(a) => switch (right) {
            .F64(b) => .F64(try checkFiniteF64(a * b)),
            else => return error.UnsupportedOp,
        },
        .F16(a) => switch (right) {
            .F16(b) => blk: {
                const res: f16 = a * b;
                if (!std.math.isFinite(f32(res))) return error.NonFiniteFloat;
                break :blk .F16(res);
            },
            else => return error.UnsupportedOp,
        },
        .AbstractFloat(a) => switch (right) {
            .AbstractFloat(b) => .AbstractFloat(try checkFiniteF64(a * b)),
            else => return error.UnsupportedOp,
        },
        else => return error.UnsupportedOp,
    };
}

fn evalDiv(left: Literal, right: Literal): Literal! {
    return switch (left) {
        .I32(a) => switch (right) {
            .I32(b) => blk: {
                if (b == 0) return error.DivisionByZero;
                if (a == std.math.minInt(i32) && b == -1) return error.Overflow;
                break :blk .I32(@divTrunc(a, b));
            },
            else => return error.UnsupportedOp,
        },
        .U32(a) => switch (right) {
            .U32(b) => if (b == 0) return error.DivisionByZero else .U32(a / b),
            else => return error.UnsupportedOp,
        },
        .I64(a) => switch (right) {
            .I64(b) => blk: {
                if (b == 0) return error.DivisionByZero;
                if (a == std.math.minInt(i64) && b == -1) return error.Overflow;
                break :blk .I64(@divTrunc(a, b));
            },
            else => return error.UnsupportedOp,
        },
        .U64(a) => switch (right) {
            .U64(b) => if (b == 0) return error.DivisionByZero else .U64(a / b),
            else => return error.UnsupportedOp,
        },
        .AbstractInt(a) => switch (right) {
            .AbstractInt(b) => blk: {
                if (b == 0) return error.DivisionByZero;
                if (a == std.math.minInt(i64) && b == -1) return error.Overflow;
                break :blk .AbstractInt(@divTrunc(a, b));
            },
            else => return error.UnsupportedOp,
        },
        .F32(a) => switch (right) {
            .F32(b) => .F32(try checkFiniteF32(a / b)),
            else => return error.UnsupportedOp,
        },
        .F64(a) => switch (right) {
            .F64(b) => .F64(try checkFiniteF64(a / b)),
            else => return error.UnsupportedOp,
        },
        .F16(a) => switch (right) {
            .F16(b) => blk: {
                const res: f16 = a / b;
                if (!std.math.isFinite(f32(res))) return error.NonFiniteFloat;
                break :blk .F16(res);
            },
            else => return error.UnsupportedOp,
        },
        .AbstractFloat(a) => switch (right) {
            .AbstractFloat(b) => .AbstractFloat(try checkFiniteF64(a / b)),
            else => return error.UnsupportedOp,
        },
        else => return error.UnsupportedOp,
    };
}

fn evalMod(left: Literal, right: Literal): Literal! {
    return switch (left) {
        .I32(a) => switch (right) {
            .I32(b) => blk: {
                if (b == 0) return error.RemainderByZero;
                if (a == std.math.minInt(i32) && b == -1) return error.Overflow;
                break :blk .I32(@rem(a, b));
            },
            else => return error.UnsupportedOp,
        },
        .U32(a) => switch (right) {
            .U32(b) => if (b == 0) return error.RemainderByZero else .U32(a % b),
            else => return error.UnsupportedOp,
        },
        .I64(a) => switch (right) {
            .I64(b) => blk: {
                if (b == 0) return error.RemainderByZero;
                if (a == std.math.minInt(i64) && b == -1) return error.Overflow;
                break :blk .I64(@rem(a, b));
            },
            else => return error.UnsupportedOp,
        },
        .U64(a) => switch (right) {
            .U64(b) => if (b == 0) return error.RemainderByZero else .U64(a % b),
            else => return error.UnsupportedOp,
        },
        .AbstractInt(a) => switch (right) {
            .AbstractInt(b) => blk: {
                if (b == 0) return error.RemainderByZero;
                if (a == std.math.minInt(i64) && b == -1) return error.Overflow;
                break :blk .AbstractInt(@rem(a, b));
            },
            else => return error.UnsupportedOp,
        },
        .F32(a) => switch (right) {
            .F32(b) => .F32(try checkFiniteF32(@rem(a, b))),
            else => return error.UnsupportedOp,
        },
        .F64(a) => switch (right) {
            .F64(b) => .F64(try checkFiniteF64(@rem(a, b))),
            else => return error.UnsupportedOp,
        },
        .AbstractFloat(a) => switch (right) {
            .AbstractFloat(b) => .AbstractFloat(try checkFiniteF64(@rem(a, b))),
            else => return error.UnsupportedOp,
        },
        else => return error.UnsupportedOp,
    };
}

fn evalEq(left: Literal, right: Literal): bool! {
    return switch (left) {
        .I32(a) => switch (right) { .I32(b) => a == b, else => return error.UnsupportedOp },
        .U32(a) => switch (right) { .U32(b) => a == b, else => return error.UnsupportedOp },
        .I64(a) => switch (right) { .I64(b) => a == b, else => return error.UnsupportedOp },
        .U64(a) => switch (right) { .U64(b) => a == b, else => return error.UnsupportedOp },
        .F32(a) => switch (right) { .F32(b) => a == b, else => return error.UnsupportedOp },
        .F64(a) => switch (right) { .F64(b) => a == b, else => return error.UnsupportedOp },
        .F16(a) => switch (right) { .F16(b) => a == b, else => return error.UnsupportedOp },
        .Bool(a) => switch (right) { .Bool(b) => a == b, else => return error.UnsupportedOp },
        .AbstractInt(a) => switch (right) { .AbstractInt(b) => a == b, else => return error.UnsupportedOp },
        .AbstractFloat(a) => switch (right) { .AbstractFloat(b) => a == b, else => return error.UnsupportedOp },
        else => return error.UnsupportedOp,
    };
}

fn evalLt(left: Literal, right: Literal): bool! {
    return switch (left) {
        .I32(a) => switch (right) { .I32(b) => a < b, else => return error.UnsupportedOp },
        .U32(a) => switch (right) { .U32(b) => a < b, else => return error.UnsupportedOp },
        .I64(a) => switch (right) { .I64(b) => a < b, else => return error.UnsupportedOp },
        .U64(a) => switch (right) { .U64(b) => a < b, else => return error.UnsupportedOp },
        .F32(a) => switch (right) { .F32(b) => a < b, else => return error.UnsupportedOp },
        .F64(a) => switch (right) { .F64(b) => a < b, else => return error.UnsupportedOp },
        .F16(a) => switch (right) { .F16(b) => a < b, else => return error.UnsupportedOp },
        .AbstractInt(a) => switch (right) { .AbstractInt(b) => a < b, else => return error.UnsupportedOp },
        .AbstractFloat(a) => switch (right) { .AbstractFloat(b) => a < b, else => return error.UnsupportedOp },
        else => return error.UnsupportedOp,
    };
}

fn evalBitAnd(left: Literal, right: Literal): Literal! {
    return switch (left) {
        .I32(a) => switch (right) { .I32(b) => .I32(a & b), else => return error.UnsupportedOp },
        .U32(a) => switch (right) { .U32(b) => .U32(a & b), else => return error.UnsupportedOp },
        .I64(a) => switch (right) { .I64(b) => .I64(a & b), else => return error.UnsupportedOp },
        .U64(a) => switch (right) { .U64(b) => .U64(a & b), else => return error.UnsupportedOp },
        .Bool(a) => switch (right) { .Bool(b) => .Bool(a && b), else => return error.UnsupportedOp },
        .AbstractInt(a) => switch (right) { .AbstractInt(b) => .AbstractInt(a & b), else => return error.UnsupportedOp },
        else => return error.UnsupportedOp,
    };
}

fn evalBitOr(left: Literal, right: Literal): Literal! {
    return switch (left) {
        .I32(a) => switch (right) { .I32(b) => .I32(a | b), else => return error.UnsupportedOp },
        .U32(a) => switch (right) { .U32(b) => .U32(a | b), else => return error.UnsupportedOp },
        .I64(a) => switch (right) { .I64(b) => .I64(a | b), else => return error.UnsupportedOp },
        .U64(a) => switch (right) { .U64(b) => .U64(a | b), else => return error.UnsupportedOp },
        .Bool(a) => switch (right) { .Bool(b) => .Bool(a || b), else => return error.UnsupportedOp },
        .AbstractInt(a) => switch (right) { .AbstractInt(b) => .AbstractInt(a | b), else => return error.UnsupportedOp },
        else => return error.UnsupportedOp,
    };
}

fn evalBitXor(left: Literal, right: Literal): Literal! {
    return switch (left) {
        .I32(a) => switch (right) { .I32(b) => .I32(a ^ b), else => return error.UnsupportedOp },
        .U32(a) => switch (right) { .U32(b) => .U32(a ^ b), else => return error.UnsupportedOp },
        .I64(a) => switch (right) { .I64(b) => .I64(a ^ b), else => return error.UnsupportedOp },
        .U64(a) => switch (right) { .U64(b) => .U64(a ^ b), else => return error.UnsupportedOp },
        .AbstractInt(a) => switch (right) { .AbstractInt(b) => .AbstractInt(a ^ b), else => return error.UnsupportedOp },
        else => return error.UnsupportedOp,
    };
}

fn evalShl(left: Literal, right: Literal): Literal! {
    const shift_amt = right.getIndex() ?? return error.ShiftOverflow;
    return switch (left) {
        .I32(a) => if (shift_amt >= 32) return error.ShiftOverflow else .I32(a << u5(shift_amt)),
        .U32(a) => if (shift_amt >= 32) return error.ShiftOverflow else .U32(a << u5(shift_amt)),
        .I64(a) => if (shift_amt >= 64) return error.ShiftOverflow else .I64(a << u6(shift_amt)),
        .U64(a) => if (shift_amt >= 64) return error.ShiftOverflow else .U64(a << u6(shift_amt)),
        .AbstractInt(a) => if (shift_amt >= 64) return error.ShiftOverflow else .AbstractInt(a << u6(shift_amt)),
        else => return error.UnsupportedOp,
    };
}

fn evalShr(left: Literal, right: Literal): Literal! {
    const shift_amt = right.getIndex() ?? return error.ShiftOverflow;
    return switch (left) {
        .I32(a) => if (shift_amt >= 32) return error.ShiftOverflow else .I32(a >> u5(shift_amt)),
        .U32(a) => if (shift_amt >= 32) return error.ShiftOverflow else .U32(a >> u5(shift_amt)),
        .I64(a) => if (shift_amt >= 64) return error.ShiftOverflow else .I64(a >> u6(shift_amt)),
        .U64(a) => if (shift_amt >= 64) return error.ShiftOverflow else .U64(a >> u6(shift_amt)),
        .AbstractInt(a) => if (shift_amt >= 64) return error.ShiftOverflow else .AbstractInt(a >> u6(shift_amt)),
        else => return error.UnsupportedOp,
    };
}

/// Evaluates a scalar `As` conversion from `lit` to `target`.
pub fn evalAsLiteral(lit: Literal, target: Scalar): Literal! {
    if (lit.scalar().eql(target)) {
        return lit;
    }
    return switch (target.kind) {
        .Bool => .Bool(!lit.isZero()),
        .Float => blk: {
            const val: f64 = switch (lit) {
                .Bool(b) => if (b) 1.0 else 0.0,
                else => lit.asF64() ?? return error.InvalidCast,
            };
            if (!std.math.isFinite(val)) return error.NonFiniteFloat;
            break :blk switch (target.width) {
                2 => .F16(f16(val)),
                4 => .F32(f32(val)),
                8 => .F64(val),
                else => return error.InvalidCast,
            };
        },
        .AbstractFloat => blk: {
            const val: f64 = lit.asF64() ?? return error.InvalidCast;
            if (!std.math.isFinite(val)) return error.NonFiniteFloat;
            break :blk .AbstractFloat(val);
        },
        .Sint => blk: {
            const val: i64 = switch (lit) {
                .Bool(b) => if (b) 1 else 0,
                .I32(v) => i64(v),
                .U32(v) => i64(v),
                .I64(v) => v,
                .U64(v) => @bitCast(v),
                .I16(v) => i64(v),
                .U16(v) => i64(v),
                .AbstractInt(v) => v,
                .F32(v) => @intFromFloat(v),
                .F64(v) => @intFromFloat(v),
                .F16(v) => @intFromFloat(f32(v)),
                .AbstractFloat(v) => @intFromFloat(v),
            };
            break :blk switch (target.width) {
                2 => .I16(i16(val)),
                4 => .I32(i32(val)),
                8 => .I64(val),
                else => return error.InvalidCast,
            };
        },
        .Uint => blk: {
            const val: u64 = switch (lit) {
                .Bool(b) => if (b) 1 else 0,
                .I32(v) => u64(u32(@bitCast(v))),
                .U32(v) => u64(v),
                .I64(v) => @bitCast(v),
                .U64(v) => v,
                .I16(v) => u64(u16(@bitCast(v))),
                .U16(v) => u64(v),
                .AbstractInt(v) => @bitCast(v),
                .F32(v) => if (v < 0.0) 0 else @intFromFloat(v),
                .F64(v) => if (v < 0.0) 0 else @intFromFloat(v),
                .F16(v) => if (v < 0.0) 0 else @intFromFloat(f32(v)),
                .AbstractFloat(v) => if (v < 0.0) 0 else @intFromFloat(v),
            };
            break :blk switch (target.width) {
                2 => .U16(u16(val)),
                4 => .U32(u32(val)),
                8 => .U64(val),
                else => return error.InvalidCast,
            };
        },
        .AbstractInt => switch (lit) {
            .AbstractInt(v) => .AbstractInt(v),
            .I32(v) => .AbstractInt(i64(v)),
            .U32(v) => .AbstractInt(i64(v)),
            .I64(v) => .AbstractInt(v),
            else => return error.InvalidCast,
        },
    };
}

/// Evaluates a scalar `Bitcast` between 32-bit or 64-bit numeric literals.
pub fn evalBitcastLiteral(lit: Literal, target: Scalar): Literal! {
    if (lit.scalar().width != target.width) {
        return error.InvalidBitcast;
    }
    if (target.width == 4) {
        const bits: u32 = switch (lit) {
            .U32(v) => v,
            .I32(v) => @bitCast(v),
            .F32(v) => @bitCast(v),
            else => return error.InvalidBitcast,
        };
        return switch (target.kind) {
            .Uint => .U32(bits),
            .Sint => .I32(@bitCast(bits)),
            .Float => blk: {
                const f: f32 = @bitCast(bits);
                if (!std.math.isFinite(f)) return error.NonFiniteFloat;
                break :blk .F32(f);
            },
            else => return error.InvalidBitcast,
        };
    }
    if (target.width == 8) {
        const bits: u64 = switch (lit) {
            .U64(v) => v,
            .I64(v) => @bitCast(v),
            .F64(v) => @bitCast(v),
            else => return error.InvalidBitcast,
        };
        return switch (target.kind) {
            .Uint => .U64(bits),
            .Sint => .I64(@bitCast(bits)),
            .Float => blk: {
                const f: f64 = @bitCast(bits);
                if (!std.math.isFinite(f)) return error.NonFiniteFloat;
                break :blk .F64(f);
            },
            else => return error.InvalidBitcast,
        };
    }
    return error.InvalidBitcast;
}

/// Evaluates a 1-argument scalar math function on `lit`.
pub fn evalMathUnary(fun: MathFunction, lit: Literal): Literal! {
    const sc = lit.scalar();
    if (sc.isFloat()) {
        const x = lit.asF64() ?? return error.InvalidMathArg;
        const res: f64 = switch (fun) {
            .Abs => @abs(x),
            .Saturate => std.math.clamp(x, 0.0, 1.0),
            .Cos => @cos(x),
            .Cosh => std.math.cosh(x),
            .Sin => @sin(x),
            .Sinh => std.math.sinh(x),
            .Tan => @tan(x),
            .Tanh => std.math.tanh(x),
            .Acos => std.math.acos(x),
            .Asin => std.math.asin(x),
            .Atan => std.math.atan(x),
            .Asinh => std.math.asinh(x),
            .Acosh => std.math.acosh(x),
            .Atanh => std.math.atanh(x),
            .Radians => x * (std.math.pi / 180.0),
            .Degrees => x * (180.0 / std.math.pi),
            .Ceil => @ceil(x),
            .Floor => @floor(x),
            .Round => @round(x),
            .Fract => x - @floor(x),
            .Trunc => @trunc(x),
            .Exp => @exp(x),
            .Exp2 => @exp2(x),
            .Log => @log(x),
            .Log2 => @log2(x),
            .Sign => if (x > 0.0) 1.0 else if (x < 0.0) -1.0 else 0.0,
            .Sqrt => @sqrt(x),
            .InverseSqrt => 1.0 / @sqrt(x),
            .QuantizeToF16 => f64(f16(x)),
            else => return error.UnsupportedOp,
        };
        if (!std.math.isFinite(res)) {
            return error.NonFiniteFloat;
        }
        return switch (lit) {
            .F16 => .F16(f16(res)),
            .F32 => .F32(f32(res)),
            .F64 => .F64(res),
            .AbstractFloat => .AbstractFloat(res),
            else => return error.UnsupportedOp,
        };
    }

    // Integer unary math functions
    return switch (fun) {
        .Abs => switch (lit) {
            .I32(v) => .I32(if (v < 0) -v else v),
            .I64(v) => .I64(if (v < 0) -v else v),
            .AbstractInt(v) => .AbstractInt(if (v < 0) -v else v),
            .U32 | .U64 => lit,
            else => return error.UnsupportedOp,
        },
        .Sign => switch (lit) {
            .I32(v) => .I32(if (v > 0) 1 else if (v < 0) -1 else 0),
            .I64(v) => .I64(if (v > 0) 1 else if (v < 0) -1 else 0),
            .AbstractInt(v) => .AbstractInt(if (v > 0) 1 else if (v < 0) -1 else 0),
            else => return error.UnsupportedOp,
        },
        .CountTrailingZeros => switch (lit) {
            .U32(v) => .U32(u32(@ctz(v))),
            .I32(v) => .I32(i32(@ctz(u32(@bitCast(v))))),
            .U64(v) => .U64(u64(@ctz(v))),
            else => return error.UnsupportedOp,
        },
        .CountLeadingZeros => switch (lit) {
            .U32(v) => .U32(u32(@clz(v))),
            .I32(v) => .I32(i32(@clz(u32(@bitCast(v))))),
            .U64(v) => .U64(u64(@clz(v))),
            else => return error.UnsupportedOp,
        },
        .CountOneBits => switch (lit) {
            .U32(v) => .U32(u32(@popCount(v))),
            .I32(v) => .I32(i32(@popCount(u32(@bitCast(v))))),
            .U64(v) => .U64(u64(@popCount(v))),
            else => return error.UnsupportedOp,
        },
        .ReverseBits => switch (lit) {
            .U32(v) => .U32(@bitReverse(v)),
            .I32(v) => .I32(@bitCast(@bitReverse(u32(@bitCast(v))))),
            .U64(v) => .U64(@bitReverse(v)),
            else => return error.UnsupportedOp,
        },
        .FirstTrailingBit => switch (lit) {
            .U32(v) => .U32(if (v == 0) 0xFFFF_FFFF else u32(@ctz(v))),
            .I32(v) => .I32(if (v == 0) -1 else i32(@ctz(u32(@bitCast(v))))),
            else => return error.UnsupportedOp,
        },
        .FirstLeadingBit => switch (lit) {
            .U32(v) => .U32(if (v == 0) 0xFFFF_FFFF else 31 - u32(@clz(v))),
            .I32(v) => blk: {
                if (v == 0 || v == -1) break :blk .I32(-1);
                const bits: u32 = if (v < 0) ~u32(@bitCast(v)) else u32(@bitCast(v));
                break :blk .I32(31 - i32(@clz(bits)));
            },
            else => return error.UnsupportedOp,
        },
        else => return error.UnsupportedOp,
    };
}

/// Evaluates a 2-argument scalar math function on `(a, b)`.
pub fn evalMathBinary(fun: MathFunction, a: Literal, b: Literal): Literal! {
    if (fun == .Min) {
        const lt = try evalLt(a, b);
        return if (lt) a else b;
    }
    if (fun == .Max) {
        const lt = try evalLt(a, b);
        return if (lt) b else a;
    }
    if (a.scalar().isFloat()) {
        const x = a.asF64() ?? return error.InvalidMathArg;
        const y = b.asF64() ?? return error.InvalidMathArg;
        const res: f64 = switch (fun) {
            .Atan2 => std.math.atan2(x, y),
            .Pow => std.math.pow(f64, x, y),
            .Step => if (y < x) 0.0 else 1.0,
            .Ldexp => x * @exp2(y),
            .Distance => @abs(x - y),
            else => return error.UnsupportedOp,
        };
        if (!std.math.isFinite(res)) return error.NonFiniteFloat;
        return switch (a) {
            .F16 => .F16(f16(res)),
            .F32 => .F32(f32(res)),
            .F64 => .F64(res),
            .AbstractFloat => .AbstractFloat(res),
            else => return error.UnsupportedOp,
        };
    }
    return error.UnsupportedOp;
}

/// Evaluates a 3-argument scalar math function on `(a, b, c)`.
pub fn evalMathTernary(fun: MathFunction, a: Literal, b: Literal, c: Literal): Literal! {
    if (fun == .Clamp) {
        const lo = try evalMathBinary(.Max, a, b);
        return try evalMathBinary(.Min, lo, c);
    }
    if (a.scalar().isFloat()) {
        const x = a.asF64() ?? return error.InvalidMathArg;
        const y = b.asF64() ?? return error.InvalidMathArg;
        const z = c.asF64() ?? return error.InvalidMathArg;
        const res: f64 = switch (fun) {
            .Fma => x * y + z,
            .Mix => x * (1.0 - z) + y * z,
            .SmoothStep => blk: {
                if (y == x) return error.InvalidMathArg;
                const t = std.math.clamp((z - x) / (y - x), 0.0, 1.0);
                break :blk t * t * (3.0 - 2.0 * t);
            },
            else => return error.UnsupportedOp,
        };
        if (!std.math.isFinite(res)) return error.NonFiniteFloat;
        return switch (a) {
            .F16 => .F16(f16(res)),
            .F32 => .F32(f32(res)),
            .F64 => .F64(res),
            .AbstractFloat => .AbstractFloat(res),
            else => return error.UnsupportedOp,
        };
    }
    return error.UnsupportedOp;
}

/// Evaluates a `RelationalFunction` on a slice of scalar `Literal`s.
pub fn evalRelational(fun: RelationalFunction, components: []const Literal): Literal! {
    return switch (fun) {
        .All => blk: {
            for (c of components) {
                switch (c) {
                    .Bool(v) => {
                        if (!v) break :blk .Bool(false);
                    },
                    else => return error.UnsupportedOp,
                }
            }
            break :blk .Bool(true);
        },
        .Any => blk: {
            for (c of components) {
                switch (c) {
                    .Bool(v) => {
                        if (v) break :blk .Bool(true);
                    },
                    else => return error.UnsupportedOp,
                }
            }
            break :blk .Bool(false);
        },
        .IsNan => if (components.len == 1) .Bool(components[0].isNaN()) else return error.UnsupportedOp,
        .IsInf => if (components.len == 1) .Bool(components[0].isInfinite()) else return error.UnsupportedOp,
    };
}
