// Naga IR expressions, literals, constants, overrides, variables, and operator/builtin enums.
// Ported from `naga-31.0.1/src/ir/mod.rs`.

const std = @import("std");
import { Handle, Range } from "./arena.cp";
import {
    Type,
    Scalar,
    ScalarKind,
    VectorSize,
    AddressSpace,
    ResourceBinding,
    MemoryDecorations,
    CooperativeSize,
    CooperativeRole,
    OverrideRef,
} from "./ir_types.cp";

/// Forward handle index for `Function` references inside `Expression.CallResult`.
pub struct FunctionRef {
    index_val: u32,

    static fn fromU32(idx: u32): FunctionRef {
        return FunctionRef{ index_val: idx };
    }

    static fn fromUsize(idx: usize): FunctionRef {
        return FunctionRef{ index_val: u32(idx) };
    }

    fn index(): usize {
        return usize(_.index_val);
    }

    fn raw(): u32 {
        return _.index_val;
    }

    fn eql(other: FunctionRef): bool {
        return _.index_val == other.index_val;
    }
}

/// A scalar literal value in Naga IR.
/// Mirrors `naga::Literal`.
pub enum Literal {
    F64: f64,
    F32: f32,
    F16: f16,
    U16: u16,
    I16: i16,
    U32: u32,
    I32: i32,
    U64: u64,
    I64: i64,
    Bool: bool,
    AbstractInt: i64,
    AbstractFloat: f64,

    /// Returns the `Scalar` type of this literal.
    fn scalar(): Scalar {
        return switch (_) {
            .F64 => Scalar.F64,
            .F32 => Scalar.F32,
            .F16 => Scalar.F16,
            .U16 => Scalar.uint(2),
            .I16 => Scalar.sint(2),
            .U32 => Scalar.U32,
            .I32 => Scalar.I32,
            .U64 => Scalar.U64,
            .I64 => Scalar.I64,
            .Bool => Scalar.BOOL,
            .AbstractInt => Scalar.ABSTRACT_INT,
            .AbstractFloat => Scalar.ABSTRACT_FLOAT,
        };
    }

    fn scalarKind(): ScalarKind {
        return _.scalar().kind;
    }

    /// Returns a zero literal for the given `Scalar`, if supported.
    static fn zero(s: Scalar): Literal? {
        return switch (s.kind) {
            .Bool => .Bool(false),
            .Sint => switch (s.width) {
                2 => .I16(0),
                4 => .I32(0),
                8 => .I64(0),
                else => null,
            },
            .Uint => switch (s.width) {
                2 => .U16(0),
                4 => .U32(0),
                8 => .U64(0),
                else => null,
            },
            .Float => switch (s.width) {
                2 => .F16(0.0),
                4 => .F32(0.0),
                8 => .F64(0.0),
                else => null,
            },
            .AbstractInt => .AbstractInt(0),
            .AbstractFloat => .AbstractFloat(0.0),
        };
    }

    /// Returns a `1` (or `true`) literal for the given `Scalar`.
    static fn one(s: Scalar): Literal? {
        return switch (s.kind) {
            .Bool => .Bool(true),
            .Sint => switch (s.width) {
                2 => .I16(1),
                4 => .I32(1),
                8 => .I64(1),
                else => null,
            },
            .Uint => switch (s.width) {
                2 => .U16(1),
                4 => .U32(1),
                8 => .U64(1),
                else => null,
            },
            .Float => switch (s.width) {
                2 => .F16(1.0),
                4 => .F32(1.0),
                8 => .F64(1.0),
                else => null,
            },
            .AbstractInt => .AbstractInt(1),
            .AbstractFloat => .AbstractFloat(1.0),
        };
    }

    /// Extracts an integer literal as `u32` if non-negative and in range.
    fn getIndex(): u32? {
        return switch (_) {
            .U32(v) => v,
            .I32(v) => if (v >= 0) u32(v) else null,
            .U16(v) => u32(v),
            .I16(v) => if (v >= 0) u32(v) else null,
            .U64(v) => if (v <= std.math.maxInt(u32)) u32(v) else null,
            .I64(v) => if (v >= 0 && v <= std.math.maxInt(u32)) u32(v) else null,
            .AbstractInt(v) => if (v >= 0 && v <= std.math.maxInt(u32)) u32(v) else null,
            else => null,
        };
    }

    /// Extracts a numeric literal as `f64` for diagnostic or constant evaluation use.
    fn asF64(): f64? {
        return switch (_) {
            .F64(v) => v,
            .F32(v) => f64(v),
            .F16(v) => f64(v),
            .U16(v) => f64(v),
            .I16(v) => f64(v),
            .U32(v) => f64(v),
            .I32(v) => f64(v),
            .U64(v) => @floatFromInt(v),
            .I64(v) => @floatFromInt(v),
            .AbstractInt(v) => @floatFromInt(v),
            .AbstractFloat(v) => v,
            .Bool => null,
        };
    }

    fn isZero(): bool {
        return switch (_) {
            .F64(v) => v == 0.0,
            .F32(v) => v == 0.0,
            .F16(v) => v == 0.0,
            .U16(v) => v == 0,
            .I16(v) => v == 0,
            .U32(v) => v == 0,
            .I32(v) => v == 0,
            .U64(v) => v == 0,
            .I64(v) => v == 0,
            .Bool(v) => !v,
            .AbstractInt(v) => v == 0,
            .AbstractFloat(v) => v == 0.0,
        };
    }

    fn isNaN(): bool {
        return switch (_) {
            .F64(v) => std.math.isNan(v),
            .F32(v) => std.math.isNan(v),
            .F16(v) => std.math.isNan(v),
            .AbstractFloat(v) => std.math.isNan(v),
            else => false,
        };
    }

    fn isInfinite(): bool {
        return switch (_) {
            .F64(v) => std.math.isInf(v),
            .F32(v) => std.math.isInf(v),
            .F16(v) => std.math.isInf(v),
            .AbstractFloat(v) => std.math.isInf(v),
            else => false,
        };
    }

    fn eql(other: Literal): bool {
        return std.meta.eql(_, other);
    }
}

/// A constant declared at module scope.
/// Mirrors `naga::Constant`.
pub struct Constant {
    name: string? = null,
    ty: Handle(Type),
    /// Refers to `Module.global_expressions`.
    init: Handle(Expression),

    fn eql(other: Constant): bool {
        const name_eq = if (a := _.name) (if (b := other.name) std.mem.eql(u8, a, b) else false) else (other.name == null);
        return name_eq && _.ty.eql(other.ty) && _.init.eql(other.init);
    }
}

/// A pipeline-overridable constant declared at module scope.
/// Mirrors `naga::Override`.
pub struct Override {
    name: string? = null,
    /// Optional `@id(N)` pipeline constant ID.
    id: u16? = null,
    ty: Handle(Type),
    /// Optional default initializer in `Module.global_expressions`.
    init: Handle(Expression)? = null,

    static fn toRef(handle: Handle(Override)): OverrideRef {
        return OverrideRef.fromU32(handle.raw());
    }

    static fn fromRef(ov_ref: OverrideRef): Handle(Override) {
        return Handle(Override).fromU32(ov_ref.raw());
    }
}

/// A variable declared at module scope.
/// Mirrors `naga::GlobalVariable`.
pub struct GlobalVariable {
    name: string? = null,
    space: AddressSpace,
    binding: ResourceBinding? = null,
    ty: Handle(Type),
    /// Optional initializer in `Module.global_expressions`.
    init: Handle(Expression)? = null,
    memory_decorations: MemoryDecorations = MemoryDecorations.EMPTY,
}

/// A variable declared at function scope.
/// Mirrors `naga::LocalVariable`.
pub struct LocalVariable {
    name: string? = null,
    ty: Handle(Type),
    /// Optional initializer in `Function.expressions`.
    init: Handle(Expression)? = null,
}

/// Unary operator.
/// Mirrors `naga::UnaryOperator`.
pub enum UnaryOperator: u8 {
    Negate = 0,
    LogicalNot = 1,
    BitwiseNot = 2,

    fn toStr(): string {
        return switch (_) {
            .Negate => "-",
            .LogicalNot => "!",
            .BitwiseNot => "~",
        };
    }
}

/// Binary operator.
/// Mirrors `naga::BinaryOperator`.
pub enum BinaryOperator: u8 {
    Add = 0,
    Subtract = 1,
    Multiply = 2,
    Divide = 3,
    Modulo = 4,
    Equal = 5,
    NotEqual = 6,
    Less = 7,
    LessEqual = 8,
    Greater = 9,
    GreaterEqual = 10,
    And = 11,
    ExclusiveOr = 12,
    InclusiveOr = 13,
    LogicalAnd = 14,
    LogicalOr = 15,
    ShiftLeft = 16,
    ShiftRight = 17,

    fn toStr(): string {
        return switch (_) {
            .Add => "+",
            .Subtract => "-",
            .Multiply => "*",
            .Divide => "/",
            .Modulo => "%",
            .Equal => "==",
            .NotEqual => "!=",
            .Less => "<",
            .LessEqual => "<=",
            .Greater => ">",
            .GreaterEqual => ">=",
            .And => "&",
            .ExclusiveOr => "^",
            .InclusiveOr => "|",
            .LogicalAnd => "&&",
            .LogicalOr => "||",
            .ShiftLeft => "<<",
            .ShiftRight => ">>",
        };
    }

    fn isComparison(): bool {
        return switch (_) {
            .Equal | .NotEqual | .Less | .LessEqual | .Greater | .GreaterEqual => true,
            else => false,
        };
    }

    fn isLogical(): bool {
        return _ == .LogicalAnd || _ == .LogicalOr;
    }

    fn isArithmetic(): bool {
        return switch (_) {
            .Add | .Subtract | .Multiply | .Divide | .Modulo => true,
            else => false,
        };
    }

    fn isBitwise(): bool {
        return switch (_) {
            .And | .ExclusiveOr | .InclusiveOr | .ShiftLeft | .ShiftRight => true,
            else => false,
        };
    }
}

/// Atomic operation applied in `Statement.Atomic`.
/// Mirrors `naga::AtomicFunction`.
pub enum AtomicFunction {
    Add,
    Subtract,
    And,
    ExclusiveOr,
    InclusiveOr,
    Min,
    Max,
    Exchange: { compare: Handle(Expression)? },
}

/// Derivative precision control hint.
/// Mirrors `naga::DerivativeControl`.
pub enum DerivativeControl: u8 {
    Coarse = 0,
    Fine = 1,
    None = 2,
}

/// Axis for screen-space derivatives.
/// Mirrors `naga::DerivativeAxis`.
pub enum DerivativeAxis: u8 {
    X = 0,
    Y = 1,
    Width = 2,
}

/// Relational built-in function.
/// Mirrors `naga::RelationalFunction`.
pub enum RelationalFunction: u8 {
    All = 0,
    Any = 1,
    IsNan = 2,
    IsInf = 3,
}

/// Built-in math function.
/// Mirrors `naga::MathFunction`.
pub enum MathFunction: u8 {
    // Comparison
    Abs,
    Min,
    Max,
    Clamp,
    Saturate,
    // Trigonometry
    Cos,
    Cosh,
    Sin,
    Sinh,
    Tan,
    Tanh,
    Acos,
    Asin,
    Atan,
    Atan2,
    Asinh,
    Acosh,
    Atanh,
    Radians,
    Degrees,
    // Decomposition
    Ceil,
    Floor,
    Round,
    Fract,
    Trunc,
    Modf,
    Frexp,
    Ldexp,
    // Exponent
    Exp,
    Exp2,
    Log,
    Log2,
    Pow,
    // Geometry
    Dot,
    Dot4I8Packed,
    Dot4U8Packed,
    Outer,
    Cross,
    Distance,
    Length,
    Normalize,
    FaceForward,
    Reflect,
    Refract,
    // Computational
    Sign,
    Fma,
    Mix,
    Step,
    SmoothStep,
    Sqrt,
    InverseSqrt,
    Inverse,
    Transpose,
    Determinant,
    QuantizeToF16,
    // Bits
    CountTrailingZeros,
    CountLeadingZeros,
    CountOneBits,
    ReverseBits,
    ExtractBits,
    InsertBits,
    FirstTrailingBit,
    FirstLeadingBit,
    // Data packing
    Pack4x8snorm,
    Pack4x8unorm,
    Pack2x16snorm,
    Pack2x16unorm,
    Pack2x16float,
    Pack4xI8,
    Pack4xU8,
    Pack4xI8Clamp,
    Pack4xU8Clamp,
    // Data unpacking
    Unpack4x8snorm,
    Unpack4x8unorm,
    Unpack2x16snorm,
    Unpack2x16unorm,
    Unpack2x16float,
    Unpack4xI8,
    Unpack4xU8,

    /// Returns the required argument count for this math function.
    fn argumentCount(): usize {
        return switch (_) {
            .Abs | .Saturate | .Cos | .Cosh | .Sin | .Sinh | .Tan | .Tanh | .Acos | .Asin | .Atan | .Asinh | .Acosh | .Atanh | .Radians | .Degrees | .Ceil | .Floor | .Round | .Fract | .Trunc | .Modf | .Frexp | .Exp | .Exp2 | .Log | .Log2 | .Length | .Normalize | .Sign | .Sqrt | .InverseSqrt | .Inverse | .Transpose | .Determinant | .QuantizeToF16 | .CountTrailingZeros | .CountLeadingZeros | .CountOneBits | .ReverseBits | .FirstTrailingBit | .FirstLeadingBit | .Pack4x8snorm | .Pack4x8unorm | .Pack2x16snorm | .Pack2x16unorm | .Pack2x16float | .Pack4xI8 | .Pack4xU8 | .Pack4xI8Clamp | .Pack4xU8Clamp | .Unpack4x8snorm | .Unpack4x8unorm | .Unpack2x16snorm | .Unpack2x16unorm | .Unpack2x16float | .Unpack4xI8 | .Unpack4xU8 => 1,
            .Min | .Max | .Atan2 | .Ldexp | .Pow | .Dot | .Dot4I8Packed | .Dot4U8Packed | .Outer | .Cross | .Distance | .Reflect | .Step => 2,
            .Clamp | .FaceForward | .Refract | .Fma | .Mix | .SmoothStep | .ExtractBits => 3,
            .InsertBits => 4,
        };
    }
}

/// Level-of-detail selector for `Expression.ImageSample`.
/// Mirrors `naga::SampleLevel`.
pub enum SampleLevel {
    Auto,
    Zero,
    Exact: Handle(Expression),
    Bias: Handle(Expression),
    Gradient: {
        x: Handle(Expression),
        y: Handle(Expression),
    },
}

/// Image query kind for `Expression.ImageQuery`.
/// Mirrors `naga::ImageQuery`.
pub enum ImageQuery {
    Size: {
        level: Handle(Expression)?,
    },
    NumLevels,
    NumLayers,
    NumSamples,
}

/// Vector component selector for swizzles and texture gather.
/// Mirrors `naga::SwizzleComponent`.
pub enum SwizzleComponent: u8 {
    X = 0,
    Y = 1,
    Z = 2,
    W = 3,

    pub const XYZW: [4]SwizzleComponent = [SwizzleComponent.X, SwizzleComponent.Y, SwizzleComponent.Z, SwizzleComponent.W];

    fn letter(): u8 {
        return switch (_) {
            .X => 'x',
            .Y => 'y',
            .Z => 'z',
            .W => 'w',
        };
    }

    fn index(): usize {
        return usize(_ as u8);
    }

    static fn fromIndex(idx: usize): SwizzleComponent? {
        return switch (idx) {
            0 => .X,
            1 => .Y,
            2 => .Z,
            3 => .W,
            else => null,
        };
    }
}

/// Quad swap direction for `GatherMode.QuadSwap`.
/// Mirrors `naga::Direction`.
pub enum Direction: u8 {
    X = 0,
    Y = 1,
    Diagonal = 2,
}

/// Subgroup gather mode for `Statement.SubgroupGather`.
/// Mirrors `naga::GatherMode`.
pub enum GatherMode {
    BroadcastFirst,
    Broadcast: Handle(Expression),
    Shuffle: Handle(Expression),
    ShuffleDown: Handle(Expression),
    ShuffleUp: Handle(Expression),
    ShuffleXor: Handle(Expression),
    QuadBroadcast: Handle(Expression),
    QuadSwap: Direction,
}

/// Subgroup arithmetic/logical operation.
/// Mirrors `naga::SubgroupOperation`.
pub enum SubgroupOperation: u8 {
    All = 0,
    Any = 1,
    Add = 2,
    Mul = 3,
    Min = 4,
    Max = 5,
    And = 6,
    Or = 7,
    Xor = 8,
}

/// Subgroup collective operation kind.
/// Mirrors `naga::CollectiveOperation`.
pub enum CollectiveOperation: u8 {
    Reduce = 0,
    InclusiveScan = 1,
    ExclusiveScan = 2,
}

/// Bit search order for subgroup ballot bit queries.
/// Mirrors `naga::BallotFindBitOrder`.
pub enum BallotFindBitOrder: u8 {
    Lsb = 0,
    Msb = 1,
}

/// Cooperative matrix load/store memory descriptor.
/// Mirrors `naga::CooperativeData`.
pub struct CooperativeData {
    pointer: Handle(Expression),
    stride: Handle(Expression),
    row_major: bool,
}

/// Query on a `HitObject` value.
/// Mirrors `naga::HitObjectQuery`.
pub enum HitObjectQuery: u8 {
    IsEmpty = 0,
    IsHit = 1,
    IsMiss = 2,
    Intersection = 3,
}

/// An SSA expression in Naga IR.
/// Mirrors `naga::Expression`.
pub enum Expression {
    Literal: Literal,
    Constant: Handle(Constant),
    Override: Handle(Override),
    ZeroValue: Handle(Type),
    Compose: {
        ty: Handle(Type),
        components: []const Handle(Expression),
    },
    Access: {
        base: Handle(Expression),
        index: Handle(Expression),
    },
    AccessIndex: {
        base: Handle(Expression),
        index: u32,
    },
    Splat: {
        size: VectorSize,
        value: Handle(Expression),
    },
    Swizzle: {
        size: VectorSize,
        vector: Handle(Expression),
        pattern: [4]SwizzleComponent,
    },
    FunctionArgument: u32,
    GlobalVariable: Handle(GlobalVariable),
    LocalVariable: Handle(LocalVariable),
    Load: {
        pointer: Handle(Expression),
    },
    ImageSample: {
        image: Handle(Expression),
        sampler: Handle(Expression),
        gather: SwizzleComponent?,
        coordinate: Handle(Expression),
        array_index: Handle(Expression)?,
        offset: Handle(Expression)?,
        level: SampleLevel,
        depth_ref: Handle(Expression)?,
        clamp_to_edge: bool,
    },
    ImageLoad: {
        image: Handle(Expression),
        coordinate: Handle(Expression),
        array_index: Handle(Expression)?,
        sample: Handle(Expression)?,
        level: Handle(Expression)?,
    },
    ImageQuery: {
        image: Handle(Expression),
        query: ImageQuery,
    },
    Unary: {
        op: UnaryOperator,
        expr: Handle(Expression),
    },
    Binary: {
        op: BinaryOperator,
        left: Handle(Expression),
        right: Handle(Expression),
    },
    Select: {
        condition: Handle(Expression),
        accept: Handle(Expression),
        reject: Handle(Expression),
    },
    Derivative: {
        axis: DerivativeAxis,
        ctrl: DerivativeControl,
        expr: Handle(Expression),
    },
    Relational: {
        fun: RelationalFunction,
        argument: Handle(Expression),
    },
    Math: {
        fun: MathFunction,
        arg: Handle(Expression),
        arg1: Handle(Expression)?,
        arg2: Handle(Expression)?,
        arg3: Handle(Expression)?,
    },
    As: {
        expr: Handle(Expression),
        target: Scalar,
    },
    Bitcast: {
        expr: Handle(Expression),
        ty: Handle(Type),
    },
    CallResult: FunctionRef,
    AtomicResult: {
        ty: Handle(Type),
        comparison: bool,
    },
    WorkGroupUniformLoadResult: {
        ty: Handle(Type),
    },
    ArrayLength: Handle(Expression),
    RayQueryVertexPositions: {
        query: Handle(Expression),
        committed: bool,
    },
    RayQueryProceedResult,
    RayQueryGetIntersection: {
        query: Handle(Expression),
        committed: bool,
    },
    HitObjectQuery: {
        hit_object: Handle(Expression),
        query: HitObjectQuery,
    },
    SubgroupBallotResult,
    SubgroupOperationResult: {
        ty: Handle(Type),
    },
    CooperativeLoad: {
        columns: CooperativeSize,
        rows: CooperativeSize,
        role: CooperativeRole,
        data: CooperativeData,
    },
    CooperativeMultiplyAdd: {
        a: Handle(Expression),
        b: Handle(Expression),
        c: Handle(Expression),
    },

    /// Returns true if this expression needs an explicit `Statement.Emit` to be evaluated.
    fn needsPreEmit(): bool {
        return switch (_) {
            .Literal | .Constant | .Override | .ZeroValue | .FunctionArgument | .GlobalVariable | .LocalVariable => true,
            else => false,
        };
    }

    /// Returns true if this expression represents a dynamically computed index.
    fn isDynamicIndex(): bool {
        return switch (_) {
            .Literal | .Constant | .ZeroValue => false,
            else => true,
        };
    }

    /// Returns true if this expression is an inlineable side-effect-free reference.
    fn isRef(): bool {
        return switch (_) {
            .FunctionArgument | .GlobalVariable | .LocalVariable => true,
            else => false,
        };
    }
}
