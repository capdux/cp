// Source: crates.io/naga@31.0.1 (https://github.com/gfx-rs/wgpu, MIT OR Apache-2.0)
// Constant-expression evaluation kernels for scalar/vector unary, binary, math,
// bit-manipulation, pack/unpack, cast, swizzle, and splat operations.
// Ported from `src/proc/constant_evaluator/{mod,behavior}.rs`.

const std = @import("std");
import {
    Scalar,
    ScalarKind,
    VectorSize,
} from "./ir_types.cp";
import {
    Literal,
    UnaryOperator,
    BinaryOperator,
    MathFunction,
    SwizzleComponent,
} from "./ir_expr.cp";

// ---------------------------------------------------------------------------
// Constant Evaluation Error & Value Representation
// ---------------------------------------------------------------------------

pub enum ConstEvalErrKind: u8 {
    Ok,
    DivisionByZero,
    RemainderByZero,
    IntegerOverflow,
    FloatNonFinite,
    InvalidShiftAmount,
    TypeMismatch,
    UnsupportedOp,
    OutOfBounds,
}

pub struct ConstScalarVal {
    pub kind: ScalarKind,
    pub width: u8,
    pub f64_val: f64,
    pub i64_val: i64,
    pub u64_val: u64,
    pub bool_val: bool,

    pub static fn fromF32(v: f32) -> ConstScalarVal {
        return ConstScalarVal{ kind: ScalarKind.Float, width: 4, f64_val: @floatCast(v), i64_val: 0, u64_val: 0, bool_val: false };
    }

    pub static fn fromF64(v: f64) -> ConstScalarVal {
        return ConstScalarVal{ kind: ScalarKind.Float, width: 8, f64_val: v, i64_val: 0, u64_val: 0, bool_val: false };
    }

    pub static fn fromI32(v: i32) -> ConstScalarVal {
        return ConstScalarVal{ kind: ScalarKind.Sint, width: 4, f64_val: 0.0, i64_val: @intCast(v), u64_val: 0, bool_val: false };
    }

    pub static fn fromI64(v: i64) -> ConstScalarVal {
        return ConstScalarVal{ kind: ScalarKind.Sint, width: 8, f64_val: 0.0, i64_val: v, u64_val: 0, bool_val: false };
    }

    pub static fn fromU32(v: u32) -> ConstScalarVal {
        return ConstScalarVal{ kind: ScalarKind.Uint, width: 4, f64_val: 0.0, i64_val: 0, u64_val: @intCast(v), bool_val: false };
    }

    pub static fn fromU64(v: u64) -> ConstScalarVal {
        return ConstScalarVal{ kind: ScalarKind.Uint, width: 8, f64_val: 0.0, i64_val: 0, u64_val: v, bool_val: false };
    }

    pub static fn fromBool(v: bool) -> ConstScalarVal {
        return ConstScalarVal{ kind: ScalarKind.Bool, width: 1, f64_val: 0.0, i64_val: 0, u64_val: 0, bool_val: v };
    }

    pub static fn fromLiteral(lit: Literal) -> ConstScalarVal {
        return switch (lit) {
            .F64 => |v| ConstScalarVal.fromF64(v),
            .F32 => |v| ConstScalarVal.fromF32(v),
            .F16 => |v| ConstScalarVal.fromF32(@floatCast(v)),
            .I32 => |v| ConstScalarVal.fromI32(v),
            .U32 => |v| ConstScalarVal.fromU32(v),
            .I16 => |v| ConstScalarVal.fromI32(@intCast(v)),
            .U16 => |v| ConstScalarVal.fromU32(@intCast(v)),
            .I64 => |v| ConstScalarVal.fromI64(v),
            .U64 => |v| ConstScalarVal.fromU64(v),
            .Bool => |v| ConstScalarVal.fromBool(v),
            .AbstractInt => |v| ConstScalarVal.fromI64(v),
            .AbstractFloat => |v| ConstScalarVal.fromF64(v),
        };
    }

    pub fn asI32() -> i32 {
        return @truncate(_.i64_val);
    }

    pub fn asU32() -> u32 {
        return @truncate(_.u64_val);
    }

    pub fn asF32() -> f32 {
        return @floatCast(_.f64_val);
    }
}

pub struct ConstScalarRes {
    pub val: ConstScalarVal,
    pub err: ConstEvalErrKind,

    pub static fn ok(v: ConstScalarVal) -> ConstScalarRes {
        return ConstScalarRes{ val: v, err: ConstEvalErrKind.Ok };
    }

    pub static fn fail(e: ConstEvalErrKind) -> ConstScalarRes {
        return ConstScalarRes{ val: ConstScalarVal.fromI32(0), err: e };
    }

    pub fn isOk() -> bool {
        return _.err == ConstEvalErrKind.Ok;
    }
}

pub struct ConstVecVal {
    pub len: u8,
    pub lanes: [4]ConstScalarVal,

    pub static fn splat(val: ConstScalarVal, count: u8) -> ConstVecVal {
        return ConstVecVal{
            len: count,
            lanes: [ val, val, val, val ],
        };
    }

    pub fn swizzle(dst_len: u8, pat: [4]SwizzleComponent) -> ConstVecVal {
        let out = ConstVecVal.splat(_.lanes[0], dst_len);
        let i: u8 = 0;
        while (i < dst_len and i < 4) {
            const src_idx: u8 = switch (pat[i]) {
                .X => 0,
                .Y => 1,
                .Z => 2,
                .W => 3,
            };
            if (src_idx < _.len) {
                out.lanes[i] = _.lanes[src_idx];
            }
            i += 1;
        }
        return out;
    }
}

// ---------------------------------------------------------------------------
// Scalar Unary & Binary Constant Evaluators
// ---------------------------------------------------------------------------

pub fn evalConstScalarUnary(op: UnaryOperator, a: ConstScalarVal) -> ConstScalarRes {
    return switch (op) {
        .Negate => switch (a.kind) {
            .Float, .AbstractFloat => ConstScalarRes.ok(ConstScalarVal{
                kind: a.kind,
                width: a.width,
                f64_val: -a.f64_val,
                i64_val: 0,
                u64_val: 0,
                bool_val: false,
            }),
            .Sint, .AbstractInt => {
                if (a.width == 4 and a.i64_val == -2147483648) {
                    return ConstScalarRes.fail(ConstEvalErrKind.IntegerOverflow);
                }
                return ConstScalarRes.ok(ConstScalarVal{
                    kind: a.kind,
                    width: a.width,
                    f64_val: 0.0,
                    i64_val: -a.i64_val,
                    u64_val: 0,
                    bool_val: false,
                });
            },
            else => ConstScalarRes.fail(ConstEvalErrKind.TypeMismatch),
        },
        .LogicalNot => {
            if (a.kind != ScalarKind.Bool) return ConstScalarRes.fail(ConstEvalErrKind.TypeMismatch);
            return ConstScalarRes.ok(ConstScalarVal.fromBool(!a.bool_val));
        },
        .BitwiseNot => switch (a.kind) {
            .Sint, .AbstractInt => ConstScalarRes.ok(ConstScalarVal{
                kind: a.kind,
                width: a.width,
                f64_val: 0.0,
                i64_val: ~a.i64_val,
                u64_val: 0,
                bool_val: false,
            }),
            .Uint => ConstScalarRes.ok(ConstScalarVal{
                kind: a.kind,
                width: a.width,
                f64_val: 0.0,
                i64_val: 0,
                u64_val: if (a.width == 4) @as(u64, ~a.asU32()) else ~a.u64_val,
                bool_val: false,
            }),
            else => ConstScalarRes.fail(ConstEvalErrKind.TypeMismatch),
        },
    };
}

pub fn evalConstScalarBinary(op: BinaryOperator, a: ConstScalarVal, b: ConstScalarVal) -> ConstScalarRes {
    if (a.kind == ScalarKind.Float or a.kind == ScalarKind.AbstractFloat) {
        const x = a.f64_val;
        const y = b.f64_val;
        return switch (op) {
            .Add => checkFiniteFloat(a.kind, a.width, x + y),
            .Subtract => checkFiniteFloat(a.kind, a.width, x - y),
            .Multiply => checkFiniteFloat(a.kind, a.width, x * y),
            .Divide => if (y == 0.0) ConstScalarRes.fail(ConstEvalErrKind.DivisionByZero) else checkFiniteFloat(a.kind, a.width, x / y),
            .Modulo => if (y == 0.0) ConstScalarRes.fail(ConstEvalErrKind.RemainderByZero) else checkFiniteFloat(a.kind, a.width, x - @trunc(x / y) * y),
            .Equal => ConstScalarRes.ok(ConstScalarVal.fromBool(x == y)),
            .NotEqual => ConstScalarRes.ok(ConstScalarVal.fromBool(x != y)),
            .Less => ConstScalarRes.ok(ConstScalarVal.fromBool(x < y)),
            .LessEqual => ConstScalarRes.ok(ConstScalarVal.fromBool(x <= y)),
            .Greater => ConstScalarRes.ok(ConstScalarVal.fromBool(x > y)),
            .GreaterEqual => ConstScalarRes.ok(ConstScalarVal.fromBool(x >= y)),
            else => ConstScalarRes.fail(ConstEvalErrKind.TypeMismatch),
        };
    }

    if (a.kind == ScalarKind.Sint or a.kind == ScalarKind.AbstractInt) {
        const x = a.i64_val;
        const y = b.i64_val;
        return switch (op) {
            .Add => ConstScalarRes.ok(ConstScalarVal{ kind: a.kind, width: a.width, f64_val: 0.0, i64_val: x +% y, u64_val: 0, bool_val: false }),
            .Subtract => ConstScalarRes.ok(ConstScalarVal{ kind: a.kind, width: a.width, f64_val: 0.0, i64_val: x -% y, u64_val: 0, bool_val: false }),
            .Multiply => ConstScalarRes.ok(ConstScalarVal{ kind: a.kind, width: a.width, f64_val: 0.0, i64_val: x *% y, u64_val: 0, bool_val: false }),
            .Divide => if (y == 0) ConstScalarRes.fail(ConstEvalErrKind.DivisionByZero) else ConstScalarRes.ok(ConstScalarVal{ kind: a.kind, width: a.width, f64_val: 0.0, i64_val: @divTrunc(x, y), u64_val: 0, bool_val: false }),
            .Modulo => if (y == 0) ConstScalarRes.fail(ConstEvalErrKind.RemainderByZero) else ConstScalarRes.ok(ConstScalarVal{ kind: a.kind, width: a.width, f64_val: 0.0, i64_val: @rem(x, y), u64_val: 0, bool_val: false }),
            .Equal => ConstScalarRes.ok(ConstScalarVal.fromBool(x == y)),
            .NotEqual => ConstScalarRes.ok(ConstScalarVal.fromBool(x != y)),
            .Less => ConstScalarRes.ok(ConstScalarVal.fromBool(x < y)),
            .LessEqual => ConstScalarRes.ok(ConstScalarVal.fromBool(x <= y)),
            .Greater => ConstScalarRes.ok(ConstScalarVal.fromBool(x > y)),
            .GreaterEqual => ConstScalarRes.ok(ConstScalarVal.fromBool(x >= y)),
            .And => ConstScalarRes.ok(ConstScalarVal{ kind: a.kind, width: a.width, f64_val: 0.0, i64_val: x & y, u64_val: 0, bool_val: false }),
            .ExclusiveOr => ConstScalarRes.ok(ConstScalarVal{ kind: a.kind, width: a.width, f64_val: 0.0, i64_val: x ^ y, u64_val: 0, bool_val: false }),
            .InclusiveOr => ConstScalarRes.ok(ConstScalarVal{ kind: a.kind, width: a.width, f64_val: 0.0, i64_val: x | y, u64_val: 0, bool_val: false }),
            .ShiftLeft => {
                const max_bits: u64 = @as(u64, a.width) * 8;
                if (b.u64_val >= max_bits) return ConstScalarRes.fail(ConstEvalErrKind.InvalidShiftAmount);
                const sh: u6 = @intCast(b.u64_val & 63);
                return ConstScalarRes.ok(ConstScalarVal{ kind: a.kind, width: a.width, f64_val: 0.0, i64_val: x << sh, u64_val: 0, bool_val: false });
            },
            .ShiftRight => {
                const max_bits: u64 = @as(u64, a.width) * 8;
                if (b.u64_val >= max_bits) return ConstScalarRes.fail(ConstEvalErrKind.InvalidShiftAmount);
                const sh: u6 = @intCast(b.u64_val & 63);
                return ConstScalarRes.ok(ConstScalarVal{ kind: a.kind, width: a.width, f64_val: 0.0, i64_val: x >> sh, u64_val: 0, bool_val: false });
            },
            else => ConstScalarRes.fail(ConstEvalErrKind.TypeMismatch),
        };
    }

    if (a.kind == ScalarKind.Uint) {
        const x = a.u64_val;
        const y = b.u64_val;
        return switch (op) {
            .Add => ConstScalarRes.ok(ConstScalarVal{ kind: a.kind, width: a.width, f64_val: 0.0, i64_val: 0, u64_val: x +% y, bool_val: false }),
            .Subtract => ConstScalarRes.ok(ConstScalarVal{ kind: a.kind, width: a.width, f64_val: 0.0, i64_val: 0, u64_val: x -% y, bool_val: false }),
            .Multiply => ConstScalarRes.ok(ConstScalarVal{ kind: a.kind, width: a.width, f64_val: 0.0, i64_val: 0, u64_val: x *% y, bool_val: false }),
            .Divide => if (y == 0) ConstScalarRes.fail(ConstEvalErrKind.DivisionByZero) else ConstScalarRes.ok(ConstScalarVal{ kind: a.kind, width: a.width, f64_val: 0.0, i64_val: 0, u64_val: x / y, bool_val: false }),
            .Modulo => if (y == 0) ConstScalarRes.fail(ConstEvalErrKind.RemainderByZero) else ConstScalarRes.ok(ConstScalarVal{ kind: a.kind, width: a.width, f64_val: 0.0, i64_val: 0, u64_val: x % y, bool_val: false }),
            .Equal => ConstScalarRes.ok(ConstScalarVal.fromBool(x == y)),
            .NotEqual => ConstScalarRes.ok(ConstScalarVal.fromBool(x != y)),
            .Less => ConstScalarRes.ok(ConstScalarVal.fromBool(x < y)),
            .LessEqual => ConstScalarRes.ok(ConstScalarVal.fromBool(x <= y)),
            .Greater => ConstScalarRes.ok(ConstScalarVal.fromBool(x > y)),
            .GreaterEqual => ConstScalarRes.ok(ConstScalarVal.fromBool(x >= y)),
            .And => ConstScalarRes.ok(ConstScalarVal{ kind: a.kind, width: a.width, f64_val: 0.0, i64_val: 0, u64_val: x & y, bool_val: false }),
            .ExclusiveOr => ConstScalarRes.ok(ConstScalarVal{ kind: a.kind, width: a.width, f64_val: 0.0, i64_val: 0, u64_val: x ^ y, bool_val: false }),
            .InclusiveOr => ConstScalarRes.ok(ConstScalarVal{ kind: a.kind, width: a.width, f64_val: 0.0, i64_val: 0, u64_val: x | y, bool_val: false }),
            .ShiftLeft => {
                const max_bits: u64 = @as(u64, a.width) * 8;
                if (y >= max_bits) return ConstScalarRes.fail(ConstEvalErrKind.InvalidShiftAmount);
                const sh: u6 = @intCast(y & 63);
                return ConstScalarRes.ok(ConstScalarVal{ kind: a.kind, width: a.width, f64_val: 0.0, i64_val: 0, u64_val: x << sh, bool_val: false });
            },
            .ShiftRight => {
                const max_bits: u64 = @as(u64, a.width) * 8;
                if (y >= max_bits) return ConstScalarRes.fail(ConstEvalErrKind.InvalidShiftAmount);
                const sh: u6 = @intCast(y & 63);
                return ConstScalarRes.ok(ConstScalarVal{ kind: a.kind, width: a.width, f64_val: 0.0, i64_val: 0, u64_val: x >> sh, bool_val: false });
            },
            else => ConstScalarRes.fail(ConstEvalErrKind.TypeMismatch),
        };
    }

    if (a.kind == ScalarKind.Bool and b.kind == ScalarKind.Bool) {
        return switch (op) {
            .Equal => ConstScalarRes.ok(ConstScalarVal.fromBool(a.bool_val == b.bool_val)),
            .NotEqual => ConstScalarRes.ok(ConstScalarVal.fromBool(a.bool_val != b.bool_val)),
            .LogicalAnd, .And => ConstScalarRes.ok(ConstScalarVal.fromBool(a.bool_val and b.bool_val)),
            .LogicalOr, .InclusiveOr => ConstScalarRes.ok(ConstScalarVal.fromBool(a.bool_val or b.bool_val)),
            else => ConstScalarRes.fail(ConstEvalErrKind.TypeMismatch),
        };
    }

    return ConstScalarRes.fail(ConstEvalErrKind.TypeMismatch);
}

fn checkFiniteFloat(kind: ScalarKind, width: u8, v: f64) -> ConstScalarRes {
    if (std.math.isNan(v) or std.math.isInf(v)) {
        return ConstScalarRes.fail(ConstEvalErrKind.FloatNonFinite);
    }
    return ConstScalarRes.ok(ConstScalarVal{
        kind: kind,
        width: width,
        f64_val: v,
        i64_val: 0,
        u64_val: 0,
        bool_val: false,
    });
}

// ---------------------------------------------------------------------------
// Scalar Math & Bit-Manipulation Constant Evaluators
// ---------------------------------------------------------------------------

pub fn evalConstMathUnaryF64(fun: MathFunction, x: f64) -> ConstScalarRes {
    const res: f64 = switch (fun) {
        .Abs => @abs(x),
        .Saturate => std.math.clamp(x, 0.0, 1.0),
        .Cos => @cos(x),
        .Sin => @sin(x),
        .Tan => @tan(x),
        .Acos => std.math.acos(x),
        .Asin => std.math.asin(x),
        .Atan => std.math.atan(x),
        .Cosh => std.math.cosh(x),
        .Sinh => std.math.sinh(x),
        .Tanh => std.math.tanh(x),
        .Acosh => std.math.acosh(x),
        .Asinh => std.math.asinh(x),
        .Atanh => std.math.atanh(x),
        .Radians => x * (std.math.pi / 180.0),
        .Degrees => x * (180.0 / std.math.pi),
        .Ceil => @ceil(x),
        .Floor => @floor(x),
        .Round => @round(x),
        .Trunc => @trunc(x),
        .Fract => x - @floor(x),
        .Exp => @exp(x),
        .Exp2 => @exp2(x),
        .Log => @log(x),
        .Log2 => @log2(x),
        .Sqrt => @sqrt(x),
        .InverseSqrt => 1.0 / @sqrt(x),
        .Sign => if (x > 0.0) 1.0 else if (x < 0.0) -1.0 else 0.0,
        else => return ConstScalarRes.fail(ConstEvalErrKind.UnsupportedOp),
    };
    return checkFiniteFloat(ScalarKind.Float, 8, res);
}

pub fn evalConstMathBinaryF64(fun: MathFunction, x: f64, y: f64) -> ConstScalarRes {
    const res: f64 = switch (fun) {
        .Min => @min(x, y),
        .Max => @max(x, y),
        .Pow => std.math.pow(f64, x, y),
        .Atan2 => std.math.atan2(x, y),
        .Step => if (x <= y) 1.0 else 0.0,
        .Distance => @abs(x - y),
        else => return ConstScalarRes.fail(ConstEvalErrKind.UnsupportedOp),
    };
    return checkFiniteFloat(ScalarKind.Float, 8, res);
}

pub fn evalConstMathTernaryF64(fun: MathFunction, a: f64, b: f64, c: f64) -> ConstScalarRes {
    const res: f64 = switch (fun) {
        .Clamp => std.math.clamp(a, b, c),
        .Fma => a * b + c,
        .Mix => a * (1.0 - c) + b * c,
        .SmoothStep => {
            if (a == b) return ConstScalarRes.fail(ConstEvalErrKind.DivisionByZero);
            const t = std.math.clamp((c - a) / (b - a), 0.0, 1.0);
            t * t * (3.0 - 2.0 * t);
        },
        else => return ConstScalarRes.fail(ConstEvalErrKind.UnsupportedOp),
    };
    return checkFiniteFloat(ScalarKind.Float, 8, res);
}

pub fn evalConstBitOpU32(fun: MathFunction, v: u32) -> ConstScalarRes {
    return switch (fun) {
        .CountTrailingZeros => ConstScalarRes.ok(ConstScalarVal.fromU32(@ctz(v))),
        .CountLeadingZeros => ConstScalarRes.ok(ConstScalarVal.fromU32(@clz(v))),
        .CountOneBits => ConstScalarRes.ok(ConstScalarVal.fromU32(@popCount(v))),
        .ReverseBits => ConstScalarRes.ok(ConstScalarVal.fromU32(@bitReverse(v))),
        .FirstTrailingBit => ConstScalarRes.ok(ConstScalarVal.fromU32(if (v == 0) 0xFFFF_FFFF else @ctz(v))),
        .FirstLeadingBit => ConstScalarRes.ok(ConstScalarVal.fromU32(if (v == 0) 0xFFFF_FFFF else 31 - @clz(v))),
        else => ConstScalarRes.fail(ConstEvalErrKind.UnsupportedOp),
    };
}

/// Evaluate WGSL `pack4x8unorm(vec4<f32>) -> u32`.
pub fn evalPack4x8Unorm(v: [4]f32) -> u32 {
    const b0: u32 = @intFromFloat(@round(std.math.clamp(v[0], 0.0, 1.0) * 255.0));
    const b1: u32 = @intFromFloat(@round(std.math.clamp(v[1], 0.0, 1.0) * 255.0));
    const b2: u32 = @intFromFloat(@round(std.math.clamp(v[2], 0.0, 1.0) * 255.0));
    const b3: u32 = @intFromFloat(@round(std.math.clamp(v[3], 0.0, 1.0) * 255.0));
    return (b0 & 0xFF) | ((b1 & 0xFF) << 8) | ((b2 & 0xFF) << 16) | ((b3 & 0xFF) << 24);
}

/// Evaluate WGSL `unpack4x8unorm(u32) -> vec4<f32>`.
pub fn evalUnpack4x8Unorm(packed_val: u32) -> [4]f32 {
    return [
        @as(f32, @floatFromInt(packed_val & 0xFF)) / 255.0,
        @as(f32, @floatFromInt((packed_val >> 8) & 0xFF)) / 255.0,
        @as(f32, @floatFromInt((packed_val >> 16) & 0xFF)) / 255.0,
        @as(f32, @floatFromInt((packed_val >> 24) & 0xFF)) / 255.0,
    ];
}

/// Evaluate WGSL `pack2x16unorm(vec2<f32>) -> u32`.
pub fn evalPack2x16Unorm(v: [2]f32) -> u32 {
    const lo: u32 = @intFromFloat(@round(std.math.clamp(v[0], 0.0, 1.0) * 65535.0));
    const hi: u32 = @intFromFloat(@round(std.math.clamp(v[1], 0.0, 1.0) * 65535.0));
    return (lo & 0xFFFF) | ((hi & 0xFFFF) << 16);
}

/// Evaluate WGSL `unpack2x16unorm(u32) -> vec2<f32>`.
pub fn evalUnpack2x16Unorm(packed_val: u32) -> [2]f32 {
    return [
        @as(f32, @floatFromInt(packed_val & 0xFFFF)) / 65535.0,
        @as(f32, @floatFromInt((packed_val >> 16) & 0xFFFF)) / 65535.0,
    ];
}
