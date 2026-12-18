// Source: crates.io/naga@31.0.1 (https://github.com/gfx-rs/wgpu, MIT OR Apache-2.0)
// Expression, composition, math-builtin, image-op, and handle validation rules.
// Ported from `src/valid/{expression,compose,handles}.rs`.

const std = @import("std");
import { Span } from "./span.cp";
import {
    Scalar,
    ScalarKind,
    VectorSize,
    ArraySize,
    AddressSpace,
    StorageAccess,
    ImageDimension,
    ImageClass,
    StorageFormat,
    TypeInner,
    Type,
} from "./ir_types.cp";
import {
    Literal,
    UnaryOperator,
    BinaryOperator,
    AtomicFunction,
    DerivativeAxis,
    DerivativeControl,
    RelationalFunction,
    MathFunction,
    SampleLevel,
    ImageQuery,
    SwizzleComponent,
    GatherMode,
    SubgroupOperation,
    CollectiveOperation,
} from "./ir_expr.cp";
import { ShaderStage } from "./ir_stmt.cp";

// ---------------------------------------------------------------------------
// ShaderStageMask & ExpressionValidationError (`src/valid/expression.rs`)
// ---------------------------------------------------------------------------

pub struct ShaderStageMask {
    pub bits: u8,

    pub static fn empty() -> ShaderStageMask {
        return ShaderStageMask{ bits: 0 };
    }

    pub static fn all() -> ShaderStageMask {
        return ShaderStageMask{ bits: 0x3F };
    }

    pub static fn vertex() -> ShaderStageMask {
        return ShaderStageMask{ bits: 1 << 0 };
    }

    pub static fn fragment() -> ShaderStageMask {
        return ShaderStageMask{ bits: 1 << 1 };
    }

    pub static fn compute() -> ShaderStageMask {
        return ShaderStageMask{ bits: 1 << 2 };
    }

    pub static fn task() -> ShaderStageMask {
        return ShaderStageMask{ bits: 1 << 3 };
    }

    pub static fn mesh() -> ShaderStageMask {
        return ShaderStageMask{ bits: 1 << 4 };
    }

    pub static fn computeLike() -> ShaderStageMask {
        return ShaderStageMask{ bits: (1 << 2) | (1 << 3) | (1 << 4) };
    }

    pub fn fromStage(stage: ShaderStage) -> ShaderStageMask {
        return switch (stage) {
            .Vertex => ShaderStageMask.vertex(),
            .Fragment => ShaderStageMask.fragment(),
            .Compute => ShaderStageMask.compute(),
            .Task => ShaderStageMask.task(),
            .Mesh => ShaderStageMask.mesh(),
            else => ShaderStageMask.all(),
        };
    }

    pub fn contains(other: ShaderStageMask) -> bool {
        return (_.bits & other.bits) == other.bits;
    }

    pub fn intersects(other: ShaderStageMask) -> bool {
        return (_.bits & other.bits) != 0;
    }

    pub fn intersect(other: ShaderStageMask) -> ShaderStageMask {
        return ShaderStageMask{ bits: _.bits & other.bits };
    }

    pub fn unionWith(other: ShaderStageMask) -> ShaderStageMask {
        return ShaderStageMask{ bits: _.bits | other.bits };
    }

    pub fn isEmpty() -> bool {
        return _.bits == 0;
    }
}

pub enum ExprValidErrorKind: u8 {
    Ok,
    NotInScope,
    InvalidBaseType,
    InvalidIndexType,
    NegativeIndex,
    IndexOutOfBounds,
    InvalidFunctionArgument,
    InvalidSplatType,
    InvalidSwizzlePattern,
    InvalidSwizzleSize,
    InvalidVectorSize,
    InvalidLoadPointer,
    InvalidUnaryOperand,
    InvalidBinaryOperands,
    InvalidSelectCondition,
    InvalidSelectBranches,
    InvalidDerivativeType,
    InvalidDerivativeStage,
    InvalidRelationalArgument,
    InvalidMathArgumentCount,
    InvalidMathArgumentType,
    InvalidCastSource,
    InvalidCastTarget,
    InvalidArrayLengthArgument,
    InvalidImageType,
    InvalidSamplerType,
    InvalidImageCoordinate,
    InvalidImageLevel,
    InvalidImageDepthRef,
    InvalidImageOffset,
    InvalidImageQuery,
    InvalidComposeType,
    InvalidComposeComponentCount,
    InvalidComposeComponentType,
    InvalidAtomicTarget,
    InvalidSubgroupOperation,
    UnsupportedCapability,
    NonConstExpression,
    ExpectedGlobalVariable,
    ExpectedLocalVariable,
    ExpectedConstant,
    ExpectedOverride,
}

pub struct ExprValidResult {
    pub kind: ExprValidErrorKind,
    pub stages: ShaderStageMask,
    pub message: string,

    pub static fn ok(stages: ShaderStageMask) -> ExprValidResult {
        return ExprValidResult{
            kind: ExprValidErrorKind.Ok,
            stages: stages,
            message: "",
        };
    }

    pub static fn okAll() -> ExprValidResult {
        return ExprValidResult.ok(ShaderStageMask.all());
    }

    pub static fn fail(kind: ExprValidErrorKind, msg: string) -> ExprValidResult {
        return ExprValidResult{
            kind: kind,
            stages: ShaderStageMask.empty(),
            message: msg,
        };
    }

    pub fn isOk() -> bool {
        return _.kind == ExprValidErrorKind.Ok;
    }
}

// ---------------------------------------------------------------------------
// Scalar & Vector Classification Helpers
// ---------------------------------------------------------------------------

pub fn scalarIsNumeric(s: Scalar) -> bool {
    return switch (s.kind) {
        .Sint, .Uint, .Float, .AbstractInt, .AbstractFloat => true,
        .Bool => false,
    };
}

pub fn scalarIsInteger(s: Scalar) -> bool {
    return switch (s.kind) {
        .Sint, .Uint, .AbstractInt => true,
        .Float, .AbstractFloat, .Bool => false,
    };
}

pub fn scalarIsSigned(s: Scalar) -> bool {
    return switch (s.kind) {
        .Sint, .Float, .AbstractInt, .AbstractFloat => true,
        .Uint, .Bool => false,
    };
}

pub fn scalarIsFloat(s: Scalar) -> bool {
    return switch (s.kind) {
        .Float, .AbstractFloat => true,
        .Sint, .Uint, .AbstractInt, .Bool => false,
    };
}

pub fn scalarIsAbstract(s: Scalar) -> bool {
    return switch (s.kind) {
        .AbstractInt, .AbstractFloat => true,
        else => false,
    };
}

pub fn scalarEqual(a: Scalar, b: Scalar) -> bool {
    return a.kind == b.kind and a.width == b.width;
}

pub fn vectorSizeToU8(sz: VectorSize) -> u8 {
    return switch (sz) {
        .Bi => 2,
        .Tri => 3,
        .Quad => 4,
    };
}

pub fn swizzleComponentIndex(c: SwizzleComponent) -> u8 {
    return switch (c) {
        .X => 0,
        .Y => 1,
        .Z => 2,
        .W => 3,
    };
}

// ---------------------------------------------------------------------------
// Literal, Unary, Binary, Select, Derivative, Relational Validation
// ---------------------------------------------------------------------------

pub fn validateLiteralValue(lit: Literal) -> ExprValidResult {
    return switch (lit) {
        .F64 => |v| if (std.math.isNan(v) or std.math.isInf(v))
            ExprValidResult.fail(ExprValidErrorKind.InvalidBaseType, "non-finite f64 literal")
        else
            ExprValidResult.okAll(),
        .F32 => |v| if (std.math.isNan(v) or std.math.isInf(v))
            ExprValidResult.fail(ExprValidErrorKind.InvalidBaseType, "non-finite f32 literal")
        else
            ExprValidResult.okAll(),
        .F16 => ExprValidResult.okAll(),
        .U32, .I32, .U64, .I64, .U16, .I16, .Bool, .AbstractInt, .AbstractFloat => ExprValidResult.okAll(),
    };
}

pub fn validateUnaryOp(op: UnaryOperator, operand_scalar: Scalar, is_vector: bool, is_matrix: bool) -> ExprValidResult {
    if (is_matrix) {
        if (op == UnaryOperator.Negate and scalarIsFloat(operand_scalar)) {
            return ExprValidResult.okAll();
        }
        return ExprValidResult.fail(ExprValidErrorKind.InvalidUnaryOperand, "matrix unary op must be negate on float");
    }
    return switch (op) {
        .Negate => {
            if (operand_scalar.kind == ScalarKind.Sint or scalarIsFloat(operand_scalar) or operand_scalar.kind == ScalarKind.AbstractInt) {
                return ExprValidResult.okAll();
            }
            return ExprValidResult.fail(ExprValidErrorKind.InvalidUnaryOperand, "negate requires signed or float operand");
        },
        .LogicalNot => {
            if (operand_scalar.kind == ScalarKind.Bool) {
                return ExprValidResult.okAll();
            }
            return ExprValidResult.fail(ExprValidErrorKind.InvalidUnaryOperand, "logical not requires bool operand");
        },
        .BitwiseNot => {
            if (scalarIsInteger(operand_scalar)) {
                return ExprValidResult.okAll();
            }
            return ExprValidResult.fail(ExprValidErrorKind.InvalidUnaryOperand, "bitwise not requires integer operand");
        },
    };
}

pub struct BinaryOperandDesc {
    pub scalar: Scalar,
    pub vec_size: u8, // 1 for scalar, 2..4 for vector
    pub mat_cols: u8, // 0 if not matrix, else 2..4
    pub mat_rows: u8, // 0 if not matrix, else 2..4

    pub static fn fromScalar(s: Scalar) -> BinaryOperandDesc {
        return BinaryOperandDesc{ scalar: s, vec_size: 1, mat_cols: 0, mat_rows: 0 };
    }

    pub static fn fromVector(s: Scalar, sz: u8) -> BinaryOperandDesc {
        return BinaryOperandDesc{ scalar: s, vec_size: sz, mat_cols: 0, mat_rows: 0 };
    }

    pub static fn fromMatrix(s: Scalar, cols: u8, rows: u8) -> BinaryOperandDesc {
        return BinaryOperandDesc{ scalar: s, vec_size: 0, mat_cols: cols, mat_rows: rows };
    }

    pub fn isScalar() -> bool {
        return _.mat_cols == 0 and _.vec_size == 1;
    }

    pub fn isVector() -> bool {
        return _.mat_cols == 0 and _.vec_size >= 2 and _.vec_size <= 4;
    }

    pub fn isMatrix() -> bool {
        return _.mat_cols >= 2 and _.mat_rows >= 2;
    }
}

pub fn validateBinaryOp(op: BinaryOperator, left: BinaryOperandDesc, right: BinaryOperandDesc) -> ExprValidResult {
    return switch (op) {
        .Add, .Subtract => {
            if (!scalarEqual(left.scalar, right.scalar) or !scalarIsNumeric(left.scalar)) {
                return ExprValidResult.fail(ExprValidErrorKind.InvalidBinaryOperands, "add/sub requires matching numeric scalars");
            }
            if (left.isMatrix() and right.isMatrix()) {
                if (left.mat_cols == right.mat_cols and left.mat_rows == right.mat_rows and scalarIsFloat(left.scalar)) {
                    return ExprValidResult.okAll();
                }
                return ExprValidResult.fail(ExprValidErrorKind.InvalidBinaryOperands, "matrix add/sub dimension mismatch");
            }
            if (!left.isMatrix() and !right.isMatrix()) {
                if (left.vec_size == right.vec_size or left.isScalar() or right.isScalar()) {
                    return ExprValidResult.okAll();
                }
            }
            return ExprValidResult.fail(ExprValidErrorKind.InvalidBinaryOperands, "add/sub shape mismatch");
        },
        .Multiply => {
            if (!scalarEqual(left.scalar, right.scalar) or !scalarIsNumeric(left.scalar)) {
                return ExprValidResult.fail(ExprValidErrorKind.InvalidBinaryOperands, "multiply requires matching numeric scalars");
            }
            if (left.isMatrix() and right.isMatrix()) {
                if (left.mat_cols == right.mat_rows and scalarIsFloat(left.scalar)) {
                    return ExprValidResult.okAll();
                }
                return ExprValidResult.fail(ExprValidErrorKind.InvalidBinaryOperands, "matrix-matrix multiply inner dimension mismatch");
            }
            if (left.isMatrix() and right.isVector()) {
                if (left.mat_cols == right.vec_size and scalarIsFloat(left.scalar)) {
                    return ExprValidResult.okAll();
                }
                return ExprValidResult.fail(ExprValidErrorKind.InvalidBinaryOperands, "matrix-vector multiply dimension mismatch");
            }
            if (left.isVector() and right.isMatrix()) {
                if (left.vec_size == right.mat_rows and scalarIsFloat(left.scalar)) {
                    return ExprValidResult.okAll();
                }
                return ExprValidResult.fail(ExprValidErrorKind.InvalidBinaryOperands, "vector-matrix multiply dimension mismatch");
            }
            if (left.isMatrix() and right.isScalar()) {
                if (scalarIsFloat(left.scalar)) return ExprValidResult.okAll();
                return ExprValidResult.fail(ExprValidErrorKind.InvalidBinaryOperands, "matrix-scalar multiply requires float");
            }
            if (left.isScalar() and right.isMatrix()) {
                if (scalarIsFloat(left.scalar)) return ExprValidResult.okAll();
                return ExprValidResult.fail(ExprValidErrorKind.InvalidBinaryOperands, "scalar-matrix multiply requires float");
            }
            if (left.vec_size == right.vec_size or left.isScalar() or right.isScalar()) {
                return ExprValidResult.okAll();
            }
            return ExprValidResult.fail(ExprValidErrorKind.InvalidBinaryOperands, "multiply vector size mismatch");
        },
        .Divide, .Modulo => {
            if (left.isMatrix() or right.isMatrix()) {
                return ExprValidResult.fail(ExprValidErrorKind.InvalidBinaryOperands, "divide/modulo does not accept matrices");
            }
            if (!scalarEqual(left.scalar, right.scalar) or !scalarIsNumeric(left.scalar)) {
                return ExprValidResult.fail(ExprValidErrorKind.InvalidBinaryOperands, "divide/modulo requires matching numeric scalars");
            }
            if (left.vec_size == right.vec_size or left.isScalar() or right.isScalar()) {
                return ExprValidResult.okAll();
            }
            return ExprValidResult.fail(ExprValidErrorKind.InvalidBinaryOperands, "divide/modulo shape mismatch");
        },
        .Equal, .NotEqual => {
            if (left.isMatrix() or right.isMatrix()) {
                return ExprValidResult.fail(ExprValidErrorKind.InvalidBinaryOperands, "equality does not accept matrices");
            }
            if (scalarEqual(left.scalar, right.scalar) and left.vec_size == right.vec_size) {
                return ExprValidResult.okAll();
            }
            return ExprValidResult.fail(ExprValidErrorKind.InvalidBinaryOperands, "equality requires identical scalar/vector types");
        },
        .Less, .LessEqual, .Greater, .GreaterEqual => {
            if (left.isMatrix() or right.isMatrix()) {
                return ExprValidResult.fail(ExprValidErrorKind.InvalidBinaryOperands, "ordering does not accept matrices");
            }
            if (scalarEqual(left.scalar, right.scalar) and scalarIsNumeric(left.scalar) and left.vec_size == right.vec_size) {
                return ExprValidResult.okAll();
            }
            return ExprValidResult.fail(ExprValidErrorKind.InvalidBinaryOperands, "ordering requires matching numeric scalar/vector types");
        },
        .LogicalAnd, .LogicalOr => {
            if (left.isScalar() and right.isScalar() and left.scalar.kind == ScalarKind.Bool and right.scalar.kind == ScalarKind.Bool) {
                return ExprValidResult.okAll();
            }
            return ExprValidResult.fail(ExprValidErrorKind.InvalidBinaryOperands, "logical ops require scalar bool operands");
        },
        .And, .ExclusiveOr, .InclusiveOr => {
            if (left.isMatrix() or right.isMatrix()) {
                return ExprValidResult.fail(ExprValidErrorKind.InvalidBinaryOperands, "bitwise op does not accept matrices");
            }
            const ok_kind = scalarIsInteger(left.scalar) or (op != BinaryOperator.ExclusiveOr and left.scalar.kind == ScalarKind.Bool);
            if (ok_kind and scalarEqual(left.scalar, right.scalar) and (left.vec_size == right.vec_size or left.isScalar() or right.isScalar())) {
                return ExprValidResult.okAll();
            }
            return ExprValidResult.fail(ExprValidErrorKind.InvalidBinaryOperands, "bitwise op requires matching integer/bool operands");
        },
        .ShiftLeft, .ShiftRight => {
            if (left.isMatrix() or right.isMatrix()) {
                return ExprValidResult.fail(ExprValidErrorKind.InvalidBinaryOperands, "shift does not accept matrices");
            }
            if (scalarIsInteger(left.scalar) and right.scalar.kind == ScalarKind.Uint and left.vec_size == right.vec_size) {
                return ExprValidResult.okAll();
            }
            return ExprValidResult.fail(ExprValidErrorKind.InvalidBinaryOperands, "shift requires integer lhs and u32 rhs of same width");
        },
    };
}

pub fn validateSelectOp(
    cond_is_bool: bool,
    cond_vec_size: u8,
    accept_vec_size: u8,
    types_equal: bool,
) -> ExprValidResult {
    if (!cond_is_bool) {
        return ExprValidResult.fail(ExprValidErrorKind.InvalidSelectCondition, "select condition must be bool or vecN<bool>");
    }
    if (!types_equal) {
        return ExprValidResult.fail(ExprValidErrorKind.InvalidSelectBranches, "select accept and reject types must match");
    }
    if (cond_vec_size != 1 and cond_vec_size != accept_vec_size) {
        return ExprValidResult.fail(ExprValidErrorKind.InvalidSelectCondition, "select vector condition size must match branch vector size");
    }
    return ExprValidResult.okAll();
}

pub fn validateDerivativeOp(
    axis: DerivativeAxis,
    ctrl: DerivativeControl,
    expr_scalar: Scalar,
    is_matrix: bool,
) -> ExprValidResult {
    * = axis;
    * = ctrl;
    if (is_matrix or expr_scalar.kind != ScalarKind.Float or expr_scalar.width != 4) {
        return ExprValidResult.fail(ExprValidErrorKind.InvalidDerivativeType, "derivative requires f32 scalar or vector");
    }
    return ExprValidResult.ok(ShaderStageMask.fragment());
}

pub fn validateRelationalOp(fun: RelationalFunction, arg_scalar: Scalar, arg_vec_size: u8) -> ExprValidResult {
    return switch (fun) {
        .All, .Any => {
            if (arg_scalar.kind == ScalarKind.Bool and arg_vec_size >= 2 and arg_vec_size <= 4) {
                return ExprValidResult.okAll();
            }
            return ExprValidResult.fail(ExprValidErrorKind.InvalidRelationalArgument, "all/any requires vecN<bool>");
        },
        .IsNan, .IsInf => {
            if (scalarIsFloat(arg_scalar) and arg_vec_size >= 1 and arg_vec_size <= 4) {
                return ExprValidResult.okAll();
            }
            return ExprValidResult.fail(ExprValidErrorKind.InvalidRelationalArgument, "isNan/isInf requires float scalar or vector");
        },
    };
}

// ---------------------------------------------------------------------------
// Swizzle & Splat Validation
// ---------------------------------------------------------------------------

pub fn validateSwizzleOp(
    src_vec_size: u8,
    dst_size: VectorSize,
    pattern: [4]SwizzleComponent,
) -> ExprValidResult {
    if (src_vec_size < 2 or src_vec_size > 4) {
        return ExprValidResult.fail(ExprValidErrorKind.InvalidVectorSize, "swizzle source must be a vector");
    }
    const out_len = vectorSizeToU8(dst_size);
    let i: u8 = 0;
    while (i < out_len) {
        const comp_idx = swizzleComponentIndex(pattern[i]);
        if (comp_idx >= src_vec_size) {
            return ExprValidResult.fail(ExprValidErrorKind.InvalidSwizzlePattern, "swizzle component out of bounds for vector size");
        }
        i += 1;
    }
    return ExprValidResult.okAll();
}

pub fn validateSplatOp(value_is_scalar: bool, size: VectorSize) -> ExprValidResult {
    * = size;
    if (!value_is_scalar) {
        return ExprValidResult.fail(ExprValidErrorKind.InvalidSplatType, "splat operand must be a scalar");
    }
    return ExprValidResult.okAll();
}

// ---------------------------------------------------------------------------
// MathFunction Arity & Type Validation (`src/valid/expression.rs`)
// ---------------------------------------------------------------------------

pub struct MathAritySpec {
    pub min_args: u8,
    pub max_args: u8,
    pub requires_float: bool,
    pub requires_int: bool,
    pub allows_matrix: bool,
}

pub fn mathFunctionArity(fun: MathFunction) -> MathAritySpec {
    return switch (fun) {
        .Abs => MathAritySpec{ min_args: 1, max_args: 1, requires_float: false, requires_int: false, allows_matrix: false },
        .Min, .Max => MathAritySpec{ min_args: 2, max_args: 2, requires_float: false, requires_int: false, allows_matrix: false },
        .Clamp => MathAritySpec{ min_args: 3, max_args: 3, requires_float: false, requires_int: false, allows_matrix: false },
        .Saturate => MathAritySpec{ min_args: 1, max_args: 1, requires_float: true, requires_int: false, allows_matrix: false },
        .Cos, .Cosh, .Sin, .Sinh, .Tan, .Tanh, .Acos, .Asin, .Atan, .Asinh, .Acosh, .Atanh, .Radians, .Degrees =>
            MathAritySpec{ min_args: 1, max_args: 1, requires_float: true, requires_int: false, allows_matrix: false },
        .Atan2 => MathAritySpec{ min_args: 2, max_args: 2, requires_float: true, requires_int: false, allows_matrix: false },
        .Ceil, .Floor, .Round, .Fract, .Trunc =>
            MathAritySpec{ min_args: 1, max_args: 1, requires_float: true, requires_int: false, allows_matrix: false },
        .Modf, .Frexp => MathAritySpec{ min_args: 1, max_args: 1, requires_float: true, requires_int: false, allows_matrix: false },
        .Ldexp => MathAritySpec{ min_args: 2, max_args: 2, requires_float: true, requires_int: false, allows_matrix: false },
        .Exp, .Exp2, .Log, .Log2, .Sqrt, .InverseSqrt =>
            MathAritySpec{ min_args: 1, max_args: 1, requires_float: true, requires_int: false, allows_matrix: false },
        .Pow => MathAritySpec{ min_args: 2, max_args: 2, requires_float: true, requires_int: false, allows_matrix: false },
        .Length, .Normalize =>
            MathAritySpec{ min_args: 1, max_args: 1, requires_float: true, requires_int: false, allows_matrix: false },
        .Distance, .Dot, .Cross, .Reflect, .Step =>
            MathAritySpec{ min_args: 2, max_args: 2, requires_float: true, requires_int: false, allows_matrix: false },
        .Fma, .Mix, .SmoothStep, .FaceForward, .Refract =>
            MathAritySpec{ min_args: 3, max_args: 3, requires_float: true, requires_int: false, allows_matrix: false },
        .Sign => MathAritySpec{ min_args: 1, max_args: 1, requires_float: false, requires_int: false, allows_matrix: false },
        .Transpose, .Determinant, .Inverse =>
            MathAritySpec{ min_args: 1, max_args: 1, requires_float: true, requires_int: false, allows_matrix: true },
        .Outer => MathAritySpec{ min_args: 2, max_args: 2, requires_float: true, requires_int: false, allows_matrix: false },
        .CountTrailingZeros, .CountLeadingZeros, .CountOneBits, .ReverseBits, .FirstTrailingBit, .FirstLeadingBit =>
            MathAritySpec{ min_args: 1, max_args: 1, requires_float: false, requires_int: true, allows_matrix: false },
        .ExtractBits => MathAritySpec{ min_args: 3, max_args: 3, requires_float: false, requires_int: true, allows_matrix: false },
        .InsertBits => MathAritySpec{ min_args: 4, max_args: 4, requires_float: false, requires_int: true, allows_matrix: false },
        .Pack4x8snorm, .Pack4x8unorm, .Pack2x16snorm, .Pack2x16unorm, .Pack2x16float =>
            MathAritySpec{ min_args: 1, max_args: 1, requires_float: true, requires_int: false, allows_matrix: false },
        .Unpack4x8snorm, .Unpack4x8unorm, .Unpack2x16snorm, .Unpack2x16unorm, .Unpack2x16float =>
            MathAritySpec{ min_args: 1, max_args: 1, requires_float: false, requires_int: true, allows_matrix: false },
        .QuantizeToF16 =>
            MathAritySpec{ min_args: 1, max_args: 1, requires_float: true, requires_int: false, allows_matrix: false },
        .Dot4I8Packed, .Dot4U8Packed =>
            MathAritySpec{ min_args: 2, max_args: 2, requires_float: false, requires_int: true, allows_matrix: false },
        else => MathAritySpec{ min_args: 1, max_args: 4, requires_float: false, requires_int: false, allows_matrix: false },
    };
}

pub fn validateMathCall(
    fun: MathFunction,
    arg_count: u8,
    arg0_scalar: Scalar,
    arg0_is_matrix: bool,
    arg0_vec_size: u8,
) -> ExprValidResult {
    const spec = mathFunctionArity(fun);
    if (arg_count < spec.min_args or arg_count > spec.max_args) {
        return ExprValidResult.fail(ExprValidErrorKind.InvalidMathArgumentCount, "wrong number of arguments to math function");
    }
    if (arg0_is_matrix and !spec.allows_matrix) {
        return ExprValidResult.fail(ExprValidErrorKind.InvalidMathArgumentType, "math function does not accept matrix argument");
    }
    if (spec.allows_matrix and !arg0_is_matrix) {
        return ExprValidResult.fail(ExprValidErrorKind.InvalidMathArgumentType, "matrix math function requires matrix argument");
    }
    if (spec.requires_float and !scalarIsFloat(arg0_scalar)) {
        return ExprValidResult.fail(ExprValidErrorKind.InvalidMathArgumentType, "math function requires float argument");
    }
    if (spec.requires_int and !scalarIsInteger(arg0_scalar)) {
        return ExprValidResult.fail(ExprValidErrorKind.InvalidMathArgumentType, "math function requires integer argument");
    }
    if (fun == MathFunction.Cross and arg0_vec_size != 3) {
        return ExprValidResult.fail(ExprValidErrorKind.InvalidMathArgumentType, "cross product requires vec3");
    }
    if ((fun == MathFunction.Dot or fun == MathFunction.Outer) and arg0_vec_size < 2) {
        return ExprValidResult.fail(ExprValidErrorKind.InvalidMathArgumentType, "dot/outer requires vector operands");
    }
    return ExprValidResult.okAll();
}

// ---------------------------------------------------------------------------
// Cast (`Expression::As`) Validation
// ---------------------------------------------------------------------------

pub fn validateCastOp(
    src_scalar: Scalar,
    src_is_matrix: bool,
    dst_kind: ScalarKind,
    dst_width: u8?,
) -> ExprValidResult {
    if (src_is_matrix) {
        if (scalarIsFloat(src_scalar) and dst_kind == ScalarKind.Float) {
            return ExprValidResult.okAll();
        }
        return ExprValidResult.fail(ExprValidErrorKind.InvalidCastTarget, "matrix cast must convert float to float");
    }
    if (w := dst_width) {
        // Explicit numeric conversion
        if (w != 1 and w != 2 and w != 4 and w != 8) {
            return ExprValidResult.fail(ExprValidErrorKind.InvalidCastTarget, "invalid scalar byte width in cast");
        }
        if (dst_kind == ScalarKind.Bool and w != 1) {
            return ExprValidResult.fail(ExprValidErrorKind.InvalidCastTarget, "bool width must be 1");
        }
        if (dst_kind == ScalarKind.Float and w != 2 and w != 4 and w != 8) {
            return ExprValidResult.fail(ExprValidErrorKind.InvalidCastTarget, "float width must be 2, 4, or 8");
        }
        return ExprValidResult.okAll();
    } else {
        // Bitcast: must preserve bit width and exclude bool
        if (src_scalar.kind == ScalarKind.Bool or dst_kind == ScalarKind.Bool) {
            return ExprValidResult.fail(ExprValidErrorKind.InvalidCastSource, "bitcast cannot involve bool");
        }
        return ExprValidResult.okAll();
    }
}

// ---------------------------------------------------------------------------
// Image Sample / Load / Query Validation
// ---------------------------------------------------------------------------

pub fn imageDimCoordComponents(dim: ImageDimension) -> u8 {
    return switch (dim) {
        .D1 => 1,
        .D2 => 2,
        .D3 => 3,
        .Cube => 3,
    };
}

pub fn validateImageSampleOp(
    dim: ImageDimension,
    is_arrayed: bool,
    is_multisampled: bool,
    is_depth: bool,
    coord_vec_size: u8,
    coord_is_float: bool,
    has_array_index: bool,
    has_depth_ref: bool,
    has_offset: bool,
    level: SampleLevel,
    sampler_is_comparison: bool,
) -> ExprValidResult {
    if (is_multisampled) {
        return ExprValidResult.fail(ExprValidErrorKind.InvalidImageType, "cannot sample multisampled image");
    }
    if (!coord_is_float) {
        return ExprValidResult.fail(ExprValidErrorKind.InvalidImageCoordinate, "image sample coordinates must be float");
    }
    const expected_coords = imageDimCoordComponents(dim);
    if (coord_vec_size != expected_coords) {
        return ExprValidResult.fail(ExprValidErrorKind.InvalidImageCoordinate, "image sample coordinate dimension mismatch");
    }
    if (is_arrayed != has_array_index) {
        return ExprValidResult.fail(ExprValidErrorKind.InvalidImageCoordinate, "arrayed image requires array_index");
    }
    if (has_depth_ref and !is_depth) {
        return ExprValidResult.fail(ExprValidErrorKind.InvalidImageDepthRef, "depth_ref only valid on depth images");
    }
    if (has_depth_ref != sampler_is_comparison) {
        return ExprValidResult.fail(ExprValidErrorKind.InvalidSamplerType, "comparison sampler requires depth_ref");
    }
    if (has_offset and dim == ImageDimension.Cube) {
        return ExprValidResult.fail(ExprValidErrorKind.InvalidImageOffset, "cube images do not support sample offset");
    }
    return switch (level) {
        .Auto, .Bias => ExprValidResult.ok(ShaderStageMask.fragment()),
        .Zero, .Exact, .Gradient => ExprValidResult.okAll(),
    };
}

pub fn validateImageLoadOp(
    dim: ImageDimension,
    is_arrayed: bool,
    is_multisampled: bool,
    coord_vec_size: u8,
    coord_is_int: bool,
    has_array_index: bool,
    has_sample: bool,
    has_level: bool,
) -> ExprValidResult {
    if (!coord_is_int) {
        return ExprValidResult.fail(ExprValidErrorKind.InvalidImageCoordinate, "image load coordinates must be integer");
    }
    const expected = imageDimCoordComponents(dim);
    if (coord_vec_size != expected) {
        return ExprValidResult.fail(ExprValidErrorKind.InvalidImageCoordinate, "image load coordinate dimension mismatch");
    }
    if (is_arrayed != has_array_index) {
        return ExprValidResult.fail(ExprValidErrorKind.InvalidImageCoordinate, "arrayed image load requires array_index");
    }
    if (is_multisampled and has_level) {
        return ExprValidResult.fail(ExprValidErrorKind.InvalidImageLevel, "multisampled image load cannot specify mip level");
    }
    if (!is_multisampled and has_sample) {
        return ExprValidResult.fail(ExprValidErrorKind.InvalidImageLevel, "non-multisampled image load cannot specify sample index");
    }
    return ExprValidResult.okAll();
}

pub fn validateImageQueryOp(
    query: ImageQuery,
    is_multisampled: bool,
    is_arrayed: bool,
    is_storage: bool,
) -> ExprValidResult {
    return switch (query) {
        .Size => |opt_level| {
            if (opt_level != null and (is_multisampled or is_storage)) {
                return ExprValidResult.fail(ExprValidErrorKind.InvalidImageQuery, "multisampled/storage image size query cannot take level");
            }
            return ExprValidResult.okAll();
        },
        .NumLevels => {
            if (is_multisampled or is_storage) {
                return ExprValidResult.fail(ExprValidErrorKind.InvalidImageQuery, "numLevels not supported for multisampled/storage image");
            }
            return ExprValidResult.okAll();
        },
        .NumLayers => {
            if (!is_arrayed) {
                return ExprValidResult.fail(ExprValidErrorKind.InvalidImageQuery, "numLayers requires arrayed image");
            }
            return ExprValidResult.okAll();
        },
        .NumSamples => {
            if (!is_multisampled) {
                return ExprValidResult.fail(ExprValidErrorKind.InvalidImageQuery, "numSamples requires multisampled image");
            }
            return ExprValidResult.okAll();
        },
    };
}

// ---------------------------------------------------------------------------
// Compose Validation (`src/valid/compose.rs`)
// ---------------------------------------------------------------------------

pub enum ComposeTargetKind: u8 {
    Vector,
    Matrix,
    Array,
    Struct,
    Other,
}

pub fn validateComposeOp(
    target_kind: ComposeTargetKind,
    expected_count: usize,
    component_count: usize,
    flattened_vector_lanes: usize,
    all_components_match: bool,
) -> ExprValidResult {
    return switch (target_kind) {
        .Vector => {
            if (flattened_vector_lanes != expected_count) {
                return ExprValidResult.fail(ExprValidErrorKind.InvalidComposeComponentCount, "vector compose lane count mismatch");
            }
            if (!all_components_match) {
                return ExprValidResult.fail(ExprValidErrorKind.InvalidComposeComponentType, "vector compose scalar type mismatch");
            }
            return ExprValidResult.okAll();
        },
        .Matrix => {
            if (component_count != expected_count) {
                return ExprValidResult.fail(ExprValidErrorKind.InvalidComposeComponentCount, "matrix compose column count mismatch");
            }
            if (!all_components_match) {
                return ExprValidResult.fail(ExprValidErrorKind.InvalidComposeComponentType, "matrix compose column vector mismatch");
            }
            return ExprValidResult.okAll();
        },
        .Array => {
            if (component_count != expected_count) {
                return ExprValidResult.fail(ExprValidErrorKind.InvalidComposeComponentCount, "array compose element count mismatch");
            }
            if (!all_components_match) {
                return ExprValidResult.fail(ExprValidErrorKind.InvalidComposeComponentType, "array compose element type mismatch");
            }
            return ExprValidResult.okAll();
        },
        .Struct => {
            if (component_count != expected_count) {
                return ExprValidResult.fail(ExprValidErrorKind.InvalidComposeComponentCount, "struct compose member count mismatch");
            }
            if (!all_components_match) {
                return ExprValidResult.fail(ExprValidErrorKind.InvalidComposeComponentType, "struct compose member type mismatch");
            }
            return ExprValidResult.okAll();
        },
        .Other => ExprValidResult.fail(ExprValidErrorKind.InvalidComposeType, "cannot compose non-composite type"),
    };
}

// ---------------------------------------------------------------------------
// Subgroup & Atomic Validation
// ---------------------------------------------------------------------------

pub fn validateSubgroupOp(
    op: SubgroupOperation,
    collective: CollectiveOperation,
    arg_scalar: Scalar,
    is_matrix: bool,
) -> ExprValidResult {
    if (is_matrix) {
        return ExprValidResult.fail(ExprValidErrorKind.InvalidSubgroupOperation, "subgroup ops do not accept matrices");
    }
    return switch (op) {
        .All, .Any => {
            if (collective != CollectiveOperation.Reduce or arg_scalar.kind != ScalarKind.Bool) {
                return ExprValidResult.fail(ExprValidErrorKind.InvalidSubgroupOperation, "subgroup all/any requires Reduce + bool");
            }
            return ExprValidResult.ok(ShaderStageMask.fragment().unionWith(ShaderStageMask.computeLike()));
        },
        .Add, .Mul, .Min, .Max => {
            if (!scalarIsNumeric(arg_scalar)) {
                return ExprValidResult.fail(ExprValidErrorKind.InvalidSubgroupOperation, "subgroup arithmetic requires numeric scalar/vector");
            }
            return ExprValidResult.ok(ShaderStageMask.fragment().unionWith(ShaderStageMask.computeLike()));
        },
        .And, .Or, .Xor => {
            if (!scalarIsInteger(arg_scalar)) {
                return ExprValidResult.fail(ExprValidErrorKind.InvalidSubgroupOperation, "subgroup bitwise op requires integer");
            }
            return ExprValidResult.ok(ShaderStageMask.fragment().unionWith(ShaderStageMask.computeLike()));
        },
    };
}

pub fn validateAtomicOp(
    fun: AtomicFunction,
    ptr_space: AddressSpace,
    atomic_scalar: Scalar,
    value_scalar: Scalar,
) -> ExprValidResult {
    const space_ok = switch (ptr_space) {
        .Storage => |acc| acc.access.contains(StorageAccess.LOAD) and acc.access.contains(StorageAccess.STORE),
        .WorkGroup => true,
        else => false,
    };
    if (!space_ok) {
        return ExprValidResult.fail(ExprValidErrorKind.InvalidAtomicTarget, "atomic target must be read-write storage or workgroup");
    }
    if (!scalarEqual(atomic_scalar, value_scalar)) {
        return ExprValidResult.fail(ExprValidErrorKind.InvalidAtomicTarget, "atomic value scalar mismatch");
    }
    return switch (fun) {
        .Add, .Subtract, .Min, .Max => {
            if (scalarIsInteger(atomic_scalar) or (atomic_scalar.kind == ScalarKind.Float and atomic_scalar.width == 4)) {
                return ExprValidResult.okAll();
            }
            return ExprValidResult.fail(ExprValidErrorKind.InvalidAtomicTarget, "atomic add/sub/min/max requires int or f32");
        },
        .And, .ExclusiveOr, .InclusiveOr => {
            if (scalarIsInteger(atomic_scalar)) return ExprValidResult.okAll();
            return ExprValidResult.fail(ExprValidErrorKind.InvalidAtomicTarget, "atomic bitwise op requires integer");
        },
        .Exchange => ExprValidResult.okAll(),
    };
}

// ---------------------------------------------------------------------------
// Handle Range & Arena Integrity Validator (`src/valid/handles.rs`)
// ---------------------------------------------------------------------------

pub struct HandleAuditReport {
    pub checked_handles: usize,
    pub invalid_handles: usize,
    pub first_bad_index: u32?,
    pub first_bad_arena: string,

    pub static fn empty() -> HandleAuditReport {
        return HandleAuditReport{
            checked_handles: 0,
            invalid_handles: 0,
            first_bad_index: null,
            first_bad_arena: "",
        };
    }

    pub fn isOk() -> bool {
        return _.invalid_handles == 0;
    }

    pub fn checkIndex(*_, arena_name: string, index: u32, arena_len: usize) -> bool {
        _.checked_handles += 1;
        if (@as(usize, index) >= arena_len) {
            _.invalid_handles += 1;
            if (_.first_bad_index == null) {
                _.first_bad_index = index;
                _.first_bad_arena = arena_name;
            }
            return false;
        }
        return true;
    }

    pub fn checkRange(*_, arena_name: string, start: u32, end: u32, arena_len: usize) -> bool {
        _.checked_handles += 1;
        if (start > end or @as(usize, end) > arena_len) {
            _.invalid_handles += 1;
            if (_.first_bad_index == null) {
                _.first_bad_index = end;
                _.first_bad_arena = arena_name;
            }
            return false;
        }
        return true;
    }

    pub fn checkForwardOnly(*_, arena_name: string, parent_idx: u32, child_idx: u32) -> bool {
        _.checked_handles += 1;
        if (child_idx >= parent_idx) {
            _.invalid_handles += 1;
            if (_.first_bad_index == null) {
                _.first_bad_index = child_idx;
                _.first_bad_arena = arena_name;
            }
            return false;
        }
        return true;
    }
}
