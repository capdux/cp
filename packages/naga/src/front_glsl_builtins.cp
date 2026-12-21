// GLSL 450/460 Standard Library Builtin Functions & Builtin Variables.
// Ported from `naga-31.0.1/src/front/glsl/{builtins,variables}.rs`.

const std = @import("std");
import { Span } from "./span.cp";
import { Handle, UniqueArena } from "./arena.cp";
import {
    Type,
    TypeInner,
    Scalar,
    ScalarKind,
    VectorSize,
    BuiltIn,
    Binding,
    ImageDimension,
    ImageClass,
    StorageFormat,
    StorageAccess,
    ArraySize,
} from "./ir_types.cp";
import {
    Expression,
    Literal,
    UnaryOperator,
    BinaryOperator,
    MathFunction,
    RelationalFunction,
    DerivativeAxis,
    DerivativeControl,
    SampleLevel,
    ImageQuery,
    SwizzleComponent,
    AtomicFunction,
    Direction,
    GatherMode,
    SubgroupOperation,
    CollectiveOperation,
    BallotFindBitOrder,
} from "./ir_expr.cp";
import {
    Block,
    Statement,
    Barrier,
    ShaderStage,
    PredeclaredType,
} from "./ir_stmt.cp";
import { GlslError } from "./front_glsl_error.cp";
import { StorageQualifier } from "./front_glsl_ast.cp";
import { GlslContext, isPointerType, derefTypeInner } from "./front_glsl_context.cp";

/// Descriptor for a GLSL built-in variable (`gl_Position`, `gl_FragCoord`, etc.).
pub struct BuiltinVarDesc {
    name: string,
    builtin: BuiltIn,
    ty: TypeInner,
    storage: StorageQualifier,
    mutable: bool,
}

/// Looks up a GLSL built-in variable by name and active `ShaderStage`.
/// Mirrors `naga::front::glsl::variables::VariableReference` builtin synthesis.
pub fn lookupBuiltinVariable(name: string, stage: ShaderStage): BuiltinVarDesc? {
    // Vertex stage builtins
    if (std.mem.eql(u8, name, "gl_Position")) {
        return BuiltinVarDesc{
            name: name,
            builtin: .Position { invariant: false },
            ty: .Vector { size: .Quad, scalar: Scalar.F32 },
            storage: if (stage == .Vertex) .Output else .Input,
            mutable: stage == .Vertex,
        };
    }
    if (std.mem.eql(u8, name, "gl_PointSize")) {
        return BuiltinVarDesc{
            name: name,
            builtin: .PointSize,
            ty: .Scalar(Scalar.F32),
            storage: if (stage == .Vertex) .Output else .Input,
            mutable: stage == .Vertex,
        };
    }
    if (std.mem.eql(u8, name, "gl_VertexID") || std.mem.eql(u8, name, "gl_VertexIndex")) {
        return BuiltinVarDesc{
            name: name,
            builtin: .VertexIndex,
            ty: .Scalar(Scalar.U32),
            storage: .Input,
            mutable: false,
        };
    }
    if (std.mem.eql(u8, name, "gl_InstanceID") || std.mem.eql(u8, name, "gl_InstanceIndex")) {
        return BuiltinVarDesc{
            name: name,
            builtin: .InstanceIndex,
            ty: .Scalar(Scalar.U32),
            storage: .Input,
            mutable: false,
        };
    }
    if (std.mem.eql(u8, name, "gl_DrawID")) {
        return BuiltinVarDesc{
            name: name,
            builtin: .DrawIndex,
            ty: .Scalar(Scalar.U32),
            storage: .Input,
            mutable: false,
        };
    }
    if (std.mem.eql(u8, name, "gl_BaseVertex")) {
        return BuiltinVarDesc{
            name: name,
            builtin: .BaseVertex,
            ty: .Scalar(Scalar.U32),
            storage: .Input,
            mutable: false,
        };
    }
    if (std.mem.eql(u8, name, "gl_BaseInstance")) {
        return BuiltinVarDesc{
            name: name,
            builtin: .BaseInstance,
            ty: .Scalar(Scalar.U32),
            storage: .Input,
            mutable: false,
        };
    }
    if (std.mem.eql(u8, name, "gl_ViewIndex")) {
        return BuiltinVarDesc{
            name: name,
            builtin: .ViewIndex,
            ty: .Scalar(Scalar.U32),
            storage: .Input,
            mutable: false,
        };
    }

    // Fragment stage builtins
    if (std.mem.eql(u8, name, "gl_FragCoord")) {
        return BuiltinVarDesc{
            name: name,
            builtin: .Position { invariant: false },
            ty: .Vector { size: .Quad, scalar: Scalar.F32 },
            storage: .Input,
            mutable: false,
        };
    }
    if (std.mem.eql(u8, name, "gl_FrontFacing")) {
        return BuiltinVarDesc{
            name: name,
            builtin: .FrontFacing,
            ty: .Scalar(Scalar.BOOL),
            storage: .Input,
            mutable: false,
        };
    }
    if (std.mem.eql(u8, name, "gl_PointCoord")) {
        return BuiltinVarDesc{
            name: name,
            builtin: .PointCoord,
            ty: .Vector { size: .Bi, scalar: Scalar.F32 },
            storage: .Input,
            mutable: false,
        };
    }
    if (std.mem.eql(u8, name, "gl_SampleID")) {
        return BuiltinVarDesc{
            name: name,
            builtin: .SampleIndex,
            ty: .Scalar(Scalar.U32),
            storage: .Input,
            mutable: false,
        };
    }
    if (std.mem.eql(u8, name, "gl_SampleMaskIn")) {
        return BuiltinVarDesc{
            name: name,
            builtin: .SampleMask,
            ty: .Scalar(Scalar.U32),
            storage: .Input,
            mutable: false,
        };
    }
    if (std.mem.eql(u8, name, "gl_SampleMask")) {
        return BuiltinVarDesc{
            name: name,
            builtin: .SampleMask,
            ty: .Scalar(Scalar.U32),
            storage: .Output,
            mutable: true,
        };
    }
    if (std.mem.eql(u8, name, "gl_FragDepth")) {
        return BuiltinVarDesc{
            name: name,
            builtin: .FragDepth,
            ty: .Scalar(Scalar.F32),
            storage: .Output,
            mutable: true,
        };
    }
    if (std.mem.eql(u8, name, "gl_PrimitiveID")) {
        return BuiltinVarDesc{
            name: name,
            builtin: .PrimitiveIndex,
            ty: .Scalar(Scalar.U32),
            storage: .Input,
            mutable: false,
        };
    }
    if (std.mem.eql(u8, name, "gl_BaryCoordEXT")) {
        return BuiltinVarDesc{
            name: name,
            builtin: .Barycentric { perspective: true },
            ty: .Vector { size: .Tri, scalar: Scalar.F32 },
            storage: .Input,
            mutable: false,
        };
    }
    if (std.mem.eql(u8, name, "gl_BaryCoordNoPerspEXT")) {
        return BuiltinVarDesc{
            name: name,
            builtin: .Barycentric { perspective: false },
            ty: .Vector { size: .Tri, scalar: Scalar.F32 },
            storage: .Input,
            mutable: false,
        };
    }

    // Compute stage builtins
    if (std.mem.eql(u8, name, "gl_NumWorkGroups")) {
        return BuiltinVarDesc{
            name: name,
            builtin: .NumWorkGroups,
            ty: .Vector { size: .Tri, scalar: Scalar.U32 },
            storage: .Input,
            mutable: false,
        };
    }
    if (std.mem.eql(u8, name, "gl_WorkGroupSize")) {
        return BuiltinVarDesc{
            name: name,
            builtin: .WorkGroupSize,
            ty: .Vector { size: .Tri, scalar: Scalar.U32 },
            storage: .Input,
            mutable: false,
        };
    }
    if (std.mem.eql(u8, name, "gl_WorkGroupID")) {
        return BuiltinVarDesc{
            name: name,
            builtin: .WorkGroupId,
            ty: .Vector { size: .Tri, scalar: Scalar.U32 },
            storage: .Input,
            mutable: false,
        };
    }
    if (std.mem.eql(u8, name, "gl_LocalInvocationID")) {
        return BuiltinVarDesc{
            name: name,
            builtin: .LocalInvocationId,
            ty: .Vector { size: .Tri, scalar: Scalar.U32 },
            storage: .Input,
            mutable: false,
        };
    }
    if (std.mem.eql(u8, name, "gl_GlobalInvocationID")) {
        return BuiltinVarDesc{
            name: name,
            builtin: .GlobalInvocationId,
            ty: .Vector { size: .Tri, scalar: Scalar.U32 },
            storage: .Input,
            mutable: false,
        };
    }
    if (std.mem.eql(u8, name, "gl_LocalInvocationIndex")) {
        return BuiltinVarDesc{
            name: name,
            builtin: .LocalInvocationIndex,
            ty: .Scalar(Scalar.U32),
            storage: .Input,
            mutable: false,
        };
    }

    // Subgroup builtins
    if (std.mem.eql(u8, name, "gl_NumSubgroups")) {
        return BuiltinVarDesc{
            name: name,
            builtin: .NumSubgroups,
            ty: .Scalar(Scalar.U32),
            storage: .Input,
            mutable: false,
        };
    }
    if (std.mem.eql(u8, name, "gl_SubgroupID")) {
        return BuiltinVarDesc{
            name: name,
            builtin: .SubgroupId,
            ty: .Scalar(Scalar.U32),
            storage: .Input,
            mutable: false,
        };
    }
    if (std.mem.eql(u8, name, "gl_SubgroupSize")) {
        return BuiltinVarDesc{
            name: name,
            builtin: .SubgroupSize,
            ty: .Scalar(Scalar.U32),
            storage: .Input,
            mutable: false,
        };
    }
    if (std.mem.eql(u8, name, "gl_SubgroupInvocationID")) {
        return BuiltinVarDesc{
            name: name,
            builtin: .SubgroupInvocationId,
            ty: .Scalar(Scalar.U32),
            storage: .Input,
            mutable: false,
        };
    }

    return null;
}

/// Result of attempting to lower a GLSL builtin function call.
pub enum BuiltinCallResult {
    /// Not a recognized GLSL builtin function name.
    NotBuiltin,
    /// Builtin lowered to a Naga `Expression` value.
    Value: Handle(Expression),
    /// Void builtin (e.g. `imageStore`, `barrier`, `memoryBarrier`).
    Void,
}

/// Maps a simple GLSL stdlib function name directly to a `MathFunction`.
pub fn lookupDirectMathBuiltin(name: string): MathFunction? {
    // Comparison & common
    if (std.mem.eql(u8, name, "abs")) return .Abs;
    if (std.mem.eql(u8, name, "sign")) return .Sign;
    if (std.mem.eql(u8, name, "floor")) return .Floor;
    if (std.mem.eql(u8, name, "trunc")) return .Trunc;
    if (std.mem.eql(u8, name, "round") || std.mem.eql(u8, name, "roundEven")) return .Round;
    if (std.mem.eql(u8, name, "ceil")) return .Ceil;
    if (std.mem.eql(u8, name, "fract")) return .Fract;
    if (std.mem.eql(u8, name, "fma")) return .Fma;
    if (std.mem.eql(u8, name, "step")) return .Step;
    if (std.mem.eql(u8, name, "smoothstep")) return .SmoothStep;
    if (std.mem.eql(u8, name, "ldexp")) return .Ldexp;

    // Trigonometry
    if (std.mem.eql(u8, name, "radians")) return .Radians;
    if (std.mem.eql(u8, name, "degrees")) return .Degrees;
    if (std.mem.eql(u8, name, "sin")) return .Sin;
    if (std.mem.eql(u8, name, "cos")) return .Cos;
    if (std.mem.eql(u8, name, "tan")) return .Tan;
    if (std.mem.eql(u8, name, "asin")) return .Asin;
    if (std.mem.eql(u8, name, "acos")) return .Acos;
    if (std.mem.eql(u8, name, "sinh")) return .Sinh;
    if (std.mem.eql(u8, name, "cosh")) return .Cosh;
    if (std.mem.eql(u8, name, "tanh")) return .Tanh;
    if (std.mem.eql(u8, name, "asinh")) return .Asinh;
    if (std.mem.eql(u8, name, "acosh")) return .Acosh;
    if (std.mem.eql(u8, name, "atanh")) return .Atanh;

    // Exponential
    if (std.mem.eql(u8, name, "pow")) return .Pow;
    if (std.mem.eql(u8, name, "exp")) return .Exp;
    if (std.mem.eql(u8, name, "log")) return .Log;
    if (std.mem.eql(u8, name, "exp2")) return .Exp2;
    if (std.mem.eql(u8, name, "log2")) return .Log2;
    if (std.mem.eql(u8, name, "sqrt")) return .Sqrt;
    if (std.mem.eql(u8, name, "inversesqrt")) return .InverseSqrt;

    // Geometric
    if (std.mem.eql(u8, name, "length")) return .Length;
    if (std.mem.eql(u8, name, "distance")) return .Distance;
    if (std.mem.eql(u8, name, "dot")) return .Dot;
    if (std.mem.eql(u8, name, "cross")) return .Cross;
    if (std.mem.eql(u8, name, "normalize")) return .Normalize;
    if (std.mem.eql(u8, name, "faceforward")) return .FaceForward;
    if (std.mem.eql(u8, name, "reflect")) return .Reflect;
    if (std.mem.eql(u8, name, "refract")) return .Refract;

    // Matrix
    if (std.mem.eql(u8, name, "outerProduct")) return .Outer;
    if (std.mem.eql(u8, name, "transpose")) return .Transpose;
    if (std.mem.eql(u8, name, "determinant")) return .Determinant;
    if (std.mem.eql(u8, name, "inverse")) return .Inverse;

    // Bitfield
    if (std.mem.eql(u8, name, "bitfieldReverse")) return .ReverseBits;
    if (std.mem.eql(u8, name, "bitCount")) return .CountOneBits;
    if (std.mem.eql(u8, name, "findLSB")) return .FirstTrailingBit;
    if (std.mem.eql(u8, name, "findMSB")) return .FirstLeadingBit;

    // Pack / Unpack
    if (std.mem.eql(u8, name, "packUnorm2x16")) return .Pack2x16unorm;
    if (std.mem.eql(u8, name, "packSnorm2x16")) return .Pack2x16snorm;
    if (std.mem.eql(u8, name, "packUnorm4x8")) return .Pack4x8unorm;
    if (std.mem.eql(u8, name, "packSnorm4x8")) return .Pack4x8snorm;
    if (std.mem.eql(u8, name, "packHalf2x16")) return .Pack2x16float;
    if (std.mem.eql(u8, name, "unpackUnorm2x16")) return .Unpack2x16unorm;
    if (std.mem.eql(u8, name, "unpackSnorm2x16")) return .Unpack2x16snorm;
    if (std.mem.eql(u8, name, "unpackUnorm4x8")) return .Unpack4x8unorm;
    if (std.mem.eql(u8, name, "unpackSnorm4x8")) return .Unpack4x8snorm;
    if (std.mem.eql(u8, name, "unpackHalf2x16")) return .Unpack2x16float;

    return null;
}

/// Checks whether `name` is a known GLSL stdlib builtin function name.
pub fn isGlslBuiltinFunction(name: string): bool {
    if (lookupDirectMathBuiltin(name) != null) return true;
    if (std.mem.eql(u8, name, "atan") ||
        std.mem.eql(u8, name, "min") ||
        std.mem.eql(u8, name, "max") ||
        std.mem.eql(u8, name, "clamp") ||
        std.mem.eql(u8, name, "mix") ||
        std.mem.eql(u8, name, "mod") ||
        std.mem.eql(u8, name, "modf") ||
        std.mem.eql(u8, name, "frexp") ||
        std.mem.eql(u8, name, "isnan") ||
        std.mem.eql(u8, name, "isinf") ||
        std.mem.eql(u8, name, "all") ||
        std.mem.eql(u8, name, "any") ||
        std.mem.eql(u8, name, "not") ||
        std.mem.eql(u8, name, "lessThan") ||
        std.mem.eql(u8, name, "lessThanEqual") ||
        std.mem.eql(u8, name, "greaterThan") ||
        std.mem.eql(u8, name, "greaterThanEqual") ||
        std.mem.eql(u8, name, "equal") ||
        std.mem.eql(u8, name, "notEqual") ||
        std.mem.eql(u8, name, "floatBitsToInt") ||
        std.mem.eql(u8, name, "floatBitsToUint") ||
        std.mem.eql(u8, name, "intBitsToFloat") ||
        std.mem.eql(u8, name, "uintBitsToFloat") ||
        std.mem.eql(u8, name, "matrixCompMult") ||
        std.mem.eql(u8, name, "bitfieldExtract") ||
        std.mem.eql(u8, name, "bitfieldInsert") ||
        std.mem.eql(u8, name, "dFdx") ||
        std.mem.eql(u8, name, "dFdy") ||
        std.mem.eql(u8, name, "fwidth") ||
        std.mem.eql(u8, name, "dFdxFine") ||
        std.mem.eql(u8, name, "dFdyFine") ||
        std.mem.eql(u8, name, "fwidthFine") ||
        std.mem.eql(u8, name, "dFdxCoarse") ||
        std.mem.eql(u8, name, "dFdyCoarse") ||
        std.mem.eql(u8, name, "fwidthCoarse") ||
        std.mem.eql(u8, name, "barrier") ||
        std.mem.eql(u8, name, "memoryBarrier") ||
        std.mem.eql(u8, name, "memoryBarrierBuffer") ||
        std.mem.eql(u8, name, "memoryBarrierShared") ||
        std.mem.eql(u8, name, "memoryBarrierImage") ||
        std.mem.eql(u8, name, "memoryBarrierAtomicCounter") ||
        std.mem.eql(u8, name, "groupMemoryBarrier"))
    {
        return true;
    }
    if (std.mem.startsWith(u8, name, "texture") ||
        std.mem.startsWith(u8, name, "texelFetch") ||
        std.mem.startsWith(u8, name, "image") ||
        std.mem.startsWith(u8, name, "atomic") ||
        std.mem.startsWith(u8, name, "subgroup"))
    {
        return true;
    }
    return false;
}

/// Lowers a GLSL built-in function call into Naga IR expressions/statements.
/// `args` are already lowered expressions (pointer for `out`/`inout`/atomic target, value for `in`).
pub fn lowerBuiltinCall(
    allocator: std.mem.Allocator,
    ctx: *GlslContext,
    name: string,
    args: []const Handle(Expression),
    span: Span,
    body: *Block,
): BuiltinCallResult! {
    // 1. Direct MathFunction builtins
    if (math_fn := lookupDirectMathBuiltin(name)) {
        return try lowerMathBuiltin(allocator, ctx, math_fn, args, span, body);
    }

    // 2. Special math builtins: atan (1 or 2 args), min, max, clamp, mix, mod, modf, frexp
    if (std.mem.eql(u8, name, "atan")) {
        if (args.len == 1) {
            return try lowerMathBuiltin(allocator, ctx, .Atan, args, span, body);
        } else if (args.len == 2) {
            return try lowerMathBuiltin(allocator, ctx, .Atan2, args, span, body);
        }
        try ctx.errors.append(allocator, GlslError.semantic("atan expects 1 or 2 arguments", span));
        return .Void;
    }
    if (std.mem.eql(u8, name, "min")) {
        return try lowerSplattingMath2(allocator, ctx, .Min, args, span, body);
    }
    if (std.mem.eql(u8, name, "max")) {
        return try lowerSplattingMath2(allocator, ctx, .Max, args, span, body);
    }
    if (std.mem.eql(u8, name, "clamp")) {
        return try lowerClampBuiltin(allocator, ctx, args, span, body);
    }
    if (std.mem.eql(u8, name, "mix")) {
        return try lowerMixBuiltin(allocator, ctx, args, span, body);
    }
    if (std.mem.eql(u8, name, "mod")) {
        return try lowerModBuiltin(allocator, ctx, args, span, body);
    }
    if (std.mem.eql(u8, name, "modf")) {
        return try lowerModfOrFrexp(allocator, ctx, .Modf, args, span, body);
    }
    if (std.mem.eql(u8, name, "frexp")) {
        return try lowerModfOrFrexp(allocator, ctx, .Frexp, args, span, body);
    }

    // 3. Relational & vector comparison builtins
    if (std.mem.eql(u8, name, "isnan")) return try lowerRelational(allocator, ctx, .IsNan, args, span, body);
    if (std.mem.eql(u8, name, "isinf")) return try lowerRelational(allocator, ctx, .IsInf, args, span, body);
    if (std.mem.eql(u8, name, "all")) return try lowerRelational(allocator, ctx, .All, args, span, body);
    if (std.mem.eql(u8, name, "any")) return try lowerRelational(allocator, ctx, .Any, args, span, body);
    if (std.mem.eql(u8, name, "not")) {
        if (args.len != 1) {
            try ctx.errors.append(allocator, GlslError.semantic("not expects 1 argument", span));
            return .Void;
        }
        const a0 = try ctx.loadIfPointer(allocator, args[0], span, body);
        const h = try ctx.addExpression(allocator, .Unary { op: .LogicalNot, expr: a0 }, span, body);
        return .Value(h);
    }
    if (std.mem.eql(u8, name, "lessThan")) return try lowerVectorCompare(allocator, ctx, .Less, args, span, body);
    if (std.mem.eql(u8, name, "lessThanEqual")) return try lowerVectorCompare(allocator, ctx, .LessEqual, args, span, body);
    if (std.mem.eql(u8, name, "greaterThan")) return try lowerVectorCompare(allocator, ctx, .Greater, args, span, body);
    if (std.mem.eql(u8, name, "greaterThanEqual")) return try lowerVectorCompare(allocator, ctx, .GreaterEqual, args, span, body);
    if (std.mem.eql(u8, name, "equal")) return try lowerVectorCompare(allocator, ctx, .Equal, args, span, body);
    if (std.mem.eql(u8, name, "notEqual")) return try lowerVectorCompare(allocator, ctx, .NotEqual, args, span, body);

    // 4. Bitcast builtins
    if (std.mem.eql(u8, name, "floatBitsToInt")) return try lowerBitcastBuiltin(allocator, ctx, Scalar.I32, args, span, body);
    if (std.mem.eql(u8, name, "floatBitsToUint")) return try lowerBitcastBuiltin(allocator, ctx, Scalar.U32, args, span, body);
    if (std.mem.eql(u8, name, "intBitsToFloat")) return try lowerBitcastBuiltin(allocator, ctx, Scalar.F32, args, span, body);
    if (std.mem.eql(u8, name, "uintBitsToFloat")) return try lowerBitcastBuiltin(allocator, ctx, Scalar.F32, args, span, body);

    // 5. Matrix component-wise multiply
    if (std.mem.eql(u8, name, "matrixCompMult")) {
        return try lowerMatrixCompMult(allocator, ctx, args, span, body);
    }

    // 6. Bitfield extract / insert
    if (std.mem.eql(u8, name, "bitfieldExtract")) {
        if (args.len != 3) {
            try ctx.errors.append(allocator, GlslError.semantic("bitfieldExtract expects 3 arguments", span));
            return .Void;
        }
        const base = try ctx.loadIfPointer(allocator, args[0], span, body);
        let offset = try ctx.loadIfPointer(allocator, args[1], span, body);
        let count = try ctx.loadIfPointer(allocator, args[2], span, body);
        offset = try ctx.explicitConversion(allocator, offset, span, Scalar.U32, body);
        count = try ctx.explicitConversion(allocator, count, span, Scalar.U32, body);
        const h = try ctx.addExpression(allocator, .Math {
            fun: .ExtractBits,
            arg: base,
            arg1: offset,
            arg2: count,
            arg3: null,
        }, span, body);
        return .Value(h);
    }
    if (std.mem.eql(u8, name, "bitfieldInsert")) {
        if (args.len != 4) {
            try ctx.errors.append(allocator, GlslError.semantic("bitfieldInsert expects 4 arguments", span));
            return .Void;
        }
        const base = try ctx.loadIfPointer(allocator, args[0], span, body);
        const insert = try ctx.loadIfPointer(allocator, args[1], span, body);
        let offset = try ctx.loadIfPointer(allocator, args[2], span, body);
        let count = try ctx.loadIfPointer(allocator, args[3], span, body);
        offset = try ctx.explicitConversion(allocator, offset, span, Scalar.U32, body);
        count = try ctx.explicitConversion(allocator, count, span, Scalar.U32, body);
        const h = try ctx.addExpression(allocator, .Math {
            fun: .InsertBits,
            arg: base,
            arg1: insert,
            arg2: offset,
            arg3: count,
        }, span, body);
        return .Value(h);
    }

    // 7. Derivative builtins
    if (std.mem.eql(u8, name, "dFdx")) return try lowerDerivative(allocator, ctx, .X, .None, args, span, body);
    if (std.mem.eql(u8, name, "dFdy")) return try lowerDerivative(allocator, ctx, .Y, .None, args, span, body);
    if (std.mem.eql(u8, name, "fwidth")) return try lowerDerivative(allocator, ctx, .Width, .None, args, span, body);
    if (std.mem.eql(u8, name, "dFdxFine")) return try lowerDerivative(allocator, ctx, .X, .Fine, args, span, body);
    if (std.mem.eql(u8, name, "dFdyFine")) return try lowerDerivative(allocator, ctx, .Y, .Fine, args, span, body);
    if (std.mem.eql(u8, name, "fwidthFine")) return try lowerDerivative(allocator, ctx, .Width, .Fine, args, span, body);
    if (std.mem.eql(u8, name, "dFdxCoarse")) return try lowerDerivative(allocator, ctx, .X, .Coarse, args, span, body);
    if (std.mem.eql(u8, name, "dFdyCoarse")) return try lowerDerivative(allocator, ctx, .Y, .Coarse, args, span, body);
    if (std.mem.eql(u8, name, "fwidthCoarse")) return try lowerDerivative(allocator, ctx, .Width, .Coarse, args, span, body);

    // 8. Barrier builtins
    if (std.mem.eql(u8, name, "barrier")) {
        try ctx.emitRestart(allocator, body, span);
        try body.push(allocator, .ControlBarrier(Barrier.WORK_GROUP), span);
        return .Void;
    }
    if (std.mem.eql(u8, name, "memoryBarrier") || std.mem.eql(u8, name, "groupMemoryBarrier")) {
        try ctx.emitRestart(allocator, body, span);
        try body.push(allocator, .MemoryBarrier(Barrier.WORK_GROUP.unionWith(Barrier.STORAGE).unionWith(Barrier.TEXTURE)), span);
        return .Void;
    }
    if (std.mem.eql(u8, name, "memoryBarrierBuffer") || std.mem.eql(u8, name, "memoryBarrierAtomicCounter")) {
        try ctx.emitRestart(allocator, body, span);
        try body.push(allocator, .MemoryBarrier(Barrier.STORAGE), span);
        return .Void;
    }
    if (std.mem.eql(u8, name, "memoryBarrierShared")) {
        try ctx.emitRestart(allocator, body, span);
        try body.push(allocator, .MemoryBarrier(Barrier.WORK_GROUP), span);
        return .Void;
    }
    if (std.mem.eql(u8, name, "memoryBarrierImage")) {
        try ctx.emitRestart(allocator, body, span);
        try body.push(allocator, .MemoryBarrier(Barrier.TEXTURE), span);
        return .Void;
    }

    // 9. Texture builtins
    if (std.mem.startsWith(u8, name, "texture") || std.mem.startsWith(u8, name, "texelFetch")) {
        return try lowerTextureBuiltin(allocator, ctx, name, args, span, body);
    }

    // 10. Storage image builtins
    if (std.mem.startsWith(u8, name, "image")) {
        return try lowerImageBuiltin(allocator, ctx, name, args, span, body);
    }

    // 11. Atomic builtins
    if (std.mem.startsWith(u8, name, "atomic")) {
        return try lowerAtomicBuiltin(allocator, ctx, name, args, span, body);
    }

    // 12. Subgroup builtins
    if (std.mem.startsWith(u8, name, "subgroup")) {
        return try lowerSubgroupBuiltin(allocator, ctx, name, args, span, body);
    }

    return .NotBuiltin;
}

// ============================================================================
// Math, Relational, Bitcast & Matrix Lowering Helpers
// ============================================================================

fn lowerMathBuiltin(
    allocator: std.mem.Allocator,
    ctx: *GlslContext,
    fun: MathFunction,
    args: []const Handle(Expression),
    span: Span,
    body: *Block,
): BuiltinCallResult! {
    const req = fun.argumentCount();
    if (args.len < req) {
        try ctx.errors.append(allocator, GlslError.semantic("Insufficient arguments to math builtin", span));
        return .Void;
    }
    let loaded: [4]Handle(Expression) = [
        Handle(Expression).fromU32(0),
        Handle(Expression).fromU32(0),
        Handle(Expression).fromU32(0),
        Handle(Expression).fromU32(0),
    ];
    let i: usize = 0;
    while (i < req) {
        loaded[i] = try ctx.loadIfPointer(allocator, args[i], span, body);
        i += 1;
    }

    // Splat scalar args for step(edge, x) and smoothstep(e0, e1, x)
    if (fun == .Step && req == 2) {
        const t1 = try ctx.resolveTypeInner(allocator, loaded[1], span);
        const t0 = try ctx.resolveTypeInner(allocator, loaded[0], span);
        switch (t1) {
            .Vector { size } => {
                if (t0 == .Scalar) {
                    loaded[0] = try ctx.splat(allocator, loaded[0], size, span, body);
                }
            },
            else => {},
        }
    } else if (fun == .SmoothStep && req == 3) {
        const t2 = try ctx.resolveTypeInner(allocator, loaded[2], span);
        switch (t2) {
            .Vector { size } => {
                const t0 = try ctx.resolveTypeInner(allocator, loaded[0], span);
                const t1 = try ctx.resolveTypeInner(allocator, loaded[1], span);
                if (t0 == .Scalar) {
                    loaded[0] = try ctx.splat(allocator, loaded[0], size, span, body);
                }
                if (t1 == .Scalar) {
                    loaded[1] = try ctx.splat(allocator, loaded[1], size, span, body);
                }
            },
            else => {},
        }
    }

    const h = try ctx.addExpression(allocator, .Math {
        fun: fun,
        arg: loaded[0],
        arg1: if (req >= 2) loaded[1] else null,
        arg2: if (req >= 3) loaded[2] else null,
        arg3: if (req >= 4) loaded[3] else null,
    }, span, body);
    return .Value(h);
}

fn lowerSplattingMath2(
    allocator: std.mem.Allocator,
    ctx: *GlslContext,
    fun: MathFunction,
    args: []const Handle(Expression),
    span: Span,
    body: *Block,
): BuiltinCallResult! {
    if (args.len != 2) {
        try ctx.errors.append(allocator, GlslError.semantic("min/max expects 2 arguments", span));
        return .Void;
    }
    let a0 = try ctx.loadIfPointer(allocator, args[0], span, body);
    let a1 = try ctx.loadIfPointer(allocator, args[1], span, body);
    const t0 = try ctx.resolveTypeInner(allocator, a0, span);
    const t1 = try ctx.resolveTypeInner(allocator, a1, span);
    switch (t0) {
        .Vector { size } => {
            if (t1 == .Scalar) {
                a1 = try ctx.splat(allocator, a1, size, span, body);
            }
        },
        .Scalar => {
            switch (t1) {
                .Vector { size } => {
                    a0 = try ctx.splat(allocator, a0, size, span, body);
                },
                else => {},
            }
        },
        else => {},
    }
    const h = try ctx.addExpression(allocator, .Math {
        fun: fun,
        arg: a0,
        arg1: a1,
        arg2: null,
        arg3: null,
    }, span, body);
    return .Value(h);
}

fn lowerClampBuiltin(
    allocator: std.mem.Allocator,
    ctx: *GlslContext,
    args: []const Handle(Expression),
    span: Span,
    body: *Block,
): BuiltinCallResult! {
    if (args.len != 3) {
        try ctx.errors.append(allocator, GlslError.semantic("clamp expects 3 arguments", span));
        return .Void;
    }
    const a0 = try ctx.loadIfPointer(allocator, args[0], span, body);
    let a1 = try ctx.loadIfPointer(allocator, args[1], span, body);
    let a2 = try ctx.loadIfPointer(allocator, args[2], span, body);
    const t0 = try ctx.resolveTypeInner(allocator, a0, span);
    switch (t0) {
        .Vector { size } => {
            const t1 = try ctx.resolveTypeInner(allocator, a1, span);
            const t2 = try ctx.resolveTypeInner(allocator, a2, span);
            if (t1 == .Scalar) a1 = try ctx.splat(allocator, a1, size, span, body);
            if (t2 == .Scalar) a2 = try ctx.splat(allocator, a2, size, span, body);
        },
        else => {},
    }
    const h = try ctx.addExpression(allocator, .Math {
        fun: .Clamp,
        arg: a0,
        arg1: a1,
        arg2: a2,
        arg3: null,
    }, span, body);
    return .Value(h);
}

fn lowerMixBuiltin(
    allocator: std.mem.Allocator,
    ctx: *GlslContext,
    args: []const Handle(Expression),
    span: Span,
    body: *Block,
): BuiltinCallResult! {
    if (args.len != 3) {
        try ctx.errors.append(allocator, GlslError.semantic("mix expects 3 arguments", span));
        return .Void;
    }
    const x = try ctx.loadIfPointer(allocator, args[0], span, body);
    const y = try ctx.loadIfPointer(allocator, args[1], span, body);
    let a = try ctx.loadIfPointer(allocator, args[2], span, body);
    const ta = try ctx.resolveTypeInner(allocator, a, span);

    // Boolean selector mix(x, y, b) -> Expression.Select { condition: b, accept: y, reject: x }
    if (ta.scalarKind() == .Bool) {
        const h = try ctx.addExpression(allocator, .Select {
            condition: a,
            accept: y,
            reject: x,
        }, span, body);
        return .Value(h);
    }

    // Float mix(x, y, a): splat scalar `a` if `x` is a vector
    const tx = try ctx.resolveTypeInner(allocator, x, span);
    switch (tx) {
        .Vector { size } => {
            if (ta == .Scalar) {
                a = try ctx.splat(allocator, a, size, span, body);
            }
        },
        else => {},
    }
    const h = try ctx.addExpression(allocator, .Math {
        fun: .Mix,
        arg: x,
        arg1: y,
        arg2: a,
        arg3: null,
    }, span, body);
    return .Value(h);
}

/// GLSL `mod(x, y)` is defined as `x - y * floor(x / y)` (unlike `%` which truncates toward zero).
fn lowerModBuiltin(
    allocator: std.mem.Allocator,
    ctx: *GlslContext,
    args: []const Handle(Expression),
    span: Span,
    body: *Block,
): BuiltinCallResult! {
    if (args.len != 2) {
        try ctx.errors.append(allocator, GlslError.semantic("mod expects 2 arguments", span));
        return .Void;
    }
    const x = try ctx.loadIfPointer(allocator, args[0], span, body);
    let y = try ctx.loadIfPointer(allocator, args[1], span, body);
    const tx = try ctx.resolveTypeInner(allocator, x, span);
    const ty = try ctx.resolveTypeInner(allocator, y, span);
    switch (tx) {
        .Vector { size } => {
            if (ty == .Scalar) {
                y = try ctx.splat(allocator, y, size, span, body);
            }
        },
        else => {},
    }
    const div = try ctx.addExpression(allocator, .Binary { op: .Divide, left: x, right: y }, span, body);
    const flr = try ctx.addExpression(allocator, .Math {
        fun: .Floor,
        arg: div,
        arg1: null,
        arg2: null,
        arg3: null,
    }, span, body);
    const prod = try ctx.addExpression(allocator, .Binary { op: .Multiply, left: y, right: flr }, span, body);
    const res = try ctx.addExpression(allocator, .Binary { op: .Subtract, left: x, right: prod }, span, body);
    return .Value(res);
}

fn lowerModfOrFrexp(
    allocator: std.mem.Allocator,
    ctx: *GlslContext,
    fun: MathFunction,
    args: []const Handle(Expression),
    span: Span,
    body: *Block,
): BuiltinCallResult! {
    if (args.len != 2) {
        try ctx.errors.append(allocator, GlslError.semantic("modf/frexp expects 2 arguments", span));
        return .Void;
    }
    const x = try ctx.loadIfPointer(allocator, args[0], span, body);
    const out_ptr = args[1];
    const call_expr = try ctx.addExpression(allocator, .Math {
        fun: fun,
        arg: x,
        arg1: null,
        arg2: null,
        arg3: null,
    }, span, body);
    const fract_part = try ctx.addExpression(allocator, .AccessIndex { base: call_expr, index: 0 }, span, body);
    const whole_part = try ctx.addExpression(allocator, .AccessIndex { base: call_expr, index: 1 }, span, body);
    try ctx.emitRestart(allocator, body, span);
    try body.push(allocator, .Store { pointer: out_ptr, value: whole_part }, span);
    return .Value(fract_part);
}

fn lowerRelational(
    allocator: std.mem.Allocator,
    ctx: *GlslContext,
    fun: RelationalFunction,
    args: []const Handle(Expression),
    span: Span,
    body: *Block,
): BuiltinCallResult! {
    if (args.len != 1) {
        try ctx.errors.append(allocator, GlslError.semantic("relational builtin expects 1 argument", span));
        return .Void;
    }
    const a0 = try ctx.loadIfPointer(allocator, args[0], span, body);
    const h = try ctx.addExpression(allocator, .Relational { fun: fun, argument: a0 }, span, body);
    return .Value(h);
}

fn lowerVectorCompare(
    allocator: std.mem.Allocator,
    ctx: *GlslContext,
    op: BinaryOperator,
    args: []const Handle(Expression),
    span: Span,
    body: *Block,
): BuiltinCallResult! {
    if (args.len != 2) {
        try ctx.errors.append(allocator, GlslError.semantic("vector comparison builtin expects 2 arguments", span));
        return .Void;
    }
    const a0 = try ctx.loadIfPointer(allocator, args[0], span, body);
    const a1 = try ctx.loadIfPointer(allocator, args[1], span, body);
    const h = try ctx.addExpression(allocator, .Binary { op: op, left: a0, right: a1 }, span, body);
    return .Value(h);
}

fn lowerBitcastBuiltin(
    allocator: std.mem.Allocator,
    ctx: *GlslContext,
    target_scalar: Scalar,
    args: []const Handle(Expression),
    span: Span,
    body: *Block,
): BuiltinCallResult! {
    if (args.len != 1) {
        try ctx.errors.append(allocator, GlslError.semantic("bitcast builtin expects 1 argument", span));
        return .Void;
    }
    const a0 = try ctx.loadIfPointer(allocator, args[0], span, body);
    const src_ty = try ctx.resolveTypeInner(allocator, a0, span);
    const dst_inner: TypeInner = switch (src_ty) {
        .Vector { size } => .Vector { size: size, scalar: target_scalar },
        else => .Scalar(target_scalar),
    };
    const dst_ty = try ctx.internType(allocator, dst_inner, span);
    const h = try ctx.addExpression(allocator, .Bitcast { expr: a0, ty: dst_ty }, span, body);
    return .Value(h);
}

fn lowerMatrixCompMult(
    allocator: std.mem.Allocator,
    ctx: *GlslContext,
    args: []const Handle(Expression),
    span: Span,
    body: *Block,
): BuiltinCallResult! {
    if (args.len != 2) {
        try ctx.errors.append(allocator, GlslError.semantic("matrixCompMult expects 2 arguments", span));
        return .Void;
    }
    const a0 = try ctx.loadIfPointer(allocator, args[0], span, body);
    const a1 = try ctx.loadIfPointer(allocator, args[1], span, body);
    const t0 = try ctx.resolveTypeInner(allocator, a0, span);
    let result: BuiltinCallResult = .Void;
    switch (t0) {
        .Matrix { columns, rows, scalar } => {
            const col_count = columns.asUsize();
            let comps = try unsafe { allocator.alloc(Handle(Expression), col_count) };
            let i: usize = 0;
            while (i < col_count) {
                const c0 = try ctx.addExpression(allocator, .AccessIndex { base: a0, index: u32(i) }, span, body);
                const c1 = try ctx.addExpression(allocator, .AccessIndex { base: a1, index: u32(i) }, span, body);
                comps[i] = try ctx.addExpression(allocator, .Binary { op: .Multiply, left: c0, right: c1 }, span, body);
                i += 1;
            }
            const mat_ty = try ctx.internMatrix(allocator, columns, rows, scalar, span);
            const h = try ctx.addExpression(allocator, .Compose { ty: mat_ty, components: comps }, span, body);
            result = .Value(h);
        },
        else => {
            const h = try ctx.addExpression(allocator, .Binary { op: .Multiply, left: a0, right: a1 }, span, body);
            result = .Value(h);
        },
    }
    return result;
}

fn lowerDerivative(
    allocator: std.mem.Allocator,
    ctx: *GlslContext,
    axis: DerivativeAxis,
    ctrl: DerivativeControl,
    args: []const Handle(Expression),
    span: Span,
    body: *Block,
): BuiltinCallResult! {
    if (args.len != 1) {
        try ctx.errors.append(allocator, GlslError.semantic("derivative builtin expects 1 argument", span));
        return .Void;
    }
    const a0 = try ctx.loadIfPointer(allocator, args[0], span, body);
    const h = try ctx.addExpression(allocator, .Derivative {
        axis: axis,
        ctrl: ctrl,
        expr: a0,
    }, span, body);
    return .Value(h);
}

// ============================================================================
// Texture, Image, Atomic & Subgroup Builtin Lowering
// ============================================================================

fn lowerTextureBuiltin(
    allocator: std.mem.Allocator,
    ctx: *GlslContext,
    name: string,
    args: []const Handle(Expression),
    span: Span,
    body: *Block,
): BuiltinCallResult! {
    if (args.len == 0) {
        try ctx.errors.append(allocator, GlslError.semantic("texture builtin expects at least 1 argument", span));
        return .Void;
    }
    const img_expr = args[0];
    const img_inner = derefTypeInner(try ctx.resolveTypeInner(allocator, img_expr, span), &ctx.module.types);

    // Texture queries
    if (std.mem.eql(u8, name, "textureSize")) {
        const level: Handle(Expression)? = if (args.len >= 2)
            try ctx.explicitConversion(allocator, try ctx.loadIfPointer(allocator, args[1], span, body), span, Scalar.U32, body)
        else
            null;
        const q = try ctx.addExpression(allocator, .ImageQuery {
            image: img_expr,
            query: .Size { level: level },
        }, span, body);
        return .Value(try ctx.explicitConversion(allocator, q, span, Scalar.I32, body));
    }
    if (std.mem.eql(u8, name, "textureQueryLevels")) {
        const q = try ctx.addExpression(allocator, .ImageQuery {
            image: img_expr,
            query: .NumLevels,
        }, span, body);
        return .Value(try ctx.explicitConversion(allocator, q, span, Scalar.I32, body));
    }
    if (std.mem.eql(u8, name, "textureSamples")) {
        const q = try ctx.addExpression(allocator, .ImageQuery {
            image: img_expr,
            query: .NumSamples,
        }, span, body);
        return .Value(try ctx.explicitConversion(allocator, q, span, Scalar.I32, body));
    }

    // texelFetch / texelFetchOffset
    if (std.mem.eql(u8, name, "texelFetch") || std.mem.eql(u8, name, "texelFetchOffset")) {
        if (args.len < 2) {
            try ctx.errors.append(allocator, GlslError.semantic("texelFetch expects at least 2 arguments", span));
            return .Void;
        }
        const raw_coord = try ctx.loadIfPointer(allocator, args[1], span, body);
        const split = try splitTextureCoord(allocator, ctx, img_inner, raw_coord, false, span, body);
        let level_expr: Handle(Expression)? = null;
        let sample_expr: Handle(Expression)? = null;
        if (args.len >= 3) {
            const third = try ctx.loadIfPointer(allocator, args[2], span, body);
            const is_ms = switch (img_inner) {
                .Image { class: img_class } => img_class.isMultisampled(),
                else => false,
            };
            if (is_ms) {
                sample_expr = third;
            } else {
                level_expr = third;
            }
        }
        const h = try ctx.addExpression(allocator, .ImageLoad {
            image: img_expr,
            coordinate: split.coord,
            array_index: split.array_index,
            sample: sample_expr,
            level: level_expr,
        }, span, body);
        return .Value(h);
    }

    // Sampling functions: texture, textureLod, textureGrad, textureOffset, textureGather, ...
    if (args.len < 2) {
        try ctx.errors.append(allocator, GlslError.semantic("texture sample expects at least 2 arguments", span));
        return .Void;
    }
    const sampler_expr = ctx.findSamplerFor(img_expr) ?? img_expr;
    const raw_coord = try ctx.loadIfPointer(allocator, args[1], span, body);
    const is_depth = switch (img_inner) {
        .Image { class: img_class } => img_class.isDepth(),
        else => false,
    };
    const is_proj = std.mem.indexOf(u8, name, "Proj") != null;
    const is_lod = std.mem.indexOf(u8, name, "Lod") != null;
    const is_grad = std.mem.indexOf(u8, name, "Grad") != null;
    const is_offset = std.mem.indexOf(u8, name, "Offset") != null;
    const is_gather = std.mem.startsWith(u8, name, "textureGather");

    const split = try splitTextureCoord(allocator, ctx, img_inner, raw_coord, is_depth && !is_gather, span, body);
    let coord = split.coord;
    let depth_ref = split.depth_ref;

    // Projective division if textureProj*
    if (is_proj) {
        const rc_inner = try ctx.resolveTypeInner(allocator, raw_coord, span);
        switch (rc_inner) {
            .Vector { size } => {
                const div_idx = size.asU32() - 1;
                const w_comp = try ctx.addExpression(allocator, .AccessIndex { base: raw_coord, index: div_idx }, span, body);
                const coord_inner = try ctx.resolveTypeInner(allocator, coord, span);
                const denom = switch (coord_inner) {
                    .Vector { size: cs } => try ctx.splat(allocator, w_comp, cs, span, body),
                    else => w_comp,
                };
                coord = try ctx.addExpression(allocator, .Binary { op: .Divide, left: coord, right: denom }, span, body);
            },
            else => {},
        }
    }

    let level: SampleLevel = .Auto;
    let offset_expr: Handle(Expression)? = null;
    let gather_comp: SwizzleComponent? = null;

    if (is_gather) {
        gather_comp = .X;
        if (is_depth && args.len >= 3) {
            depth_ref = try ctx.loadIfPointer(allocator, args[2], span, body);
            if (is_offset && args.len >= 4) {
                offset_expr = try ctx.loadIfPointer(allocator, args[3], span, body);
            }
        } else if (is_offset && args.len >= 3) {
            offset_expr = try ctx.loadIfPointer(allocator, args[2], span, body);
        }
    } else if (is_lod) {
        if (args.len >= 3) {
            const lod_val = try ctx.loadIfPointer(allocator, args[2], span, body);
            level = .Exact(lod_val);
        }
        if (is_offset && args.len >= 4) {
            offset_expr = try ctx.loadIfPointer(allocator, args[3], span, body);
        }
    } else if (is_grad) {
        if (args.len >= 4) {
            const gx = try ctx.loadIfPointer(allocator, args[2], span, body);
            const gy = try ctx.loadIfPointer(allocator, args[3], span, body);
            level = .Gradient { x: gx, y: gy };
        }
        if (is_offset && args.len >= 5) {
            offset_expr = try ctx.loadIfPointer(allocator, args[4], span, body);
        }
    } else if (is_offset) {
        if (args.len >= 3) {
            offset_expr = try ctx.loadIfPointer(allocator, args[2], span, body);
        }
        if (args.len >= 4) {
            const bias = try ctx.loadIfPointer(allocator, args[3], span, body);
            level = .Bias(bias);
        }
    } else if (args.len >= 3) {
        const bias = try ctx.loadIfPointer(allocator, args[2], span, body);
        level = .Bias(bias);
    }

    const h = try ctx.addExpression(allocator, .ImageSample {
        image: img_expr,
        sampler: sampler_expr,
        gather: gather_comp,
        coordinate: coord,
        array_index: split.array_index,
        offset: offset_expr,
        level: level,
        depth_ref: depth_ref,
        clamp_to_edge: false,
    }, span, body);
    return .Value(h);
}

struct SplitCoord {
    coord: Handle(Expression),
    array_index: Handle(Expression)?,
    depth_ref: Handle(Expression)?,
}

fn splitTextureCoord(
    allocator: std.mem.Allocator,
    ctx: *GlslContext,
    img_inner: TypeInner,
    raw_coord: Handle(Expression),
    has_depth_ref: bool,
    span: Span,
    body: *Block,
): SplitCoord! {
    const dim_info = switch (img_inner) {
        .Image { dim, arrayed } => struct { d: ImageDimension, a: bool }{ d: dim, a: arrayed },
        else => return SplitCoord{ coord: raw_coord, array_index: null, depth_ref: null },
    };
    const base_comps = dim_info.d.coordinateCount();
    const rc_inner = try ctx.resolveTypeInner(allocator, raw_coord, span);
    const rc_comps: u32 = switch (rc_inner) {
        .Scalar => 1,
        .Vector { size } => size.asU32(),
        else => base_comps,
    };

    let coord = raw_coord;
    let array_index: Handle(Expression)? = null;
    let depth_ref: Handle(Expression)? = null;

    if (rc_comps > base_comps) {
        if (base_comps == 1) {
            coord = try ctx.addExpression(allocator, .AccessIndex { base: raw_coord, index: 0 }, span, body);
        } else if (vs := VectorSize.fromU32(base_comps)) {
            coord = try ctx.addExpression(allocator, .Swizzle {
                size: vs,
                vector: raw_coord,
                pattern: SwizzleComponent.XYZW,
            }, span, body);
        }
        let next_idx = base_comps;
        if (dim_info.a && next_idx < rc_comps) {
            const raw_layer = try ctx.addExpression(allocator, .AccessIndex { base: raw_coord, index: next_idx }, span, body);
            array_index = try ctx.explicitConversion(allocator, raw_layer, span, Scalar.I32, body);
            next_idx += 1;
        }
        if (has_depth_ref && next_idx < rc_comps) {
            depth_ref = try ctx.addExpression(allocator, .AccessIndex { base: raw_coord, index: next_idx }, span, body);
        }
    }

    return SplitCoord{
        coord: coord,
        array_index: array_index,
        depth_ref: depth_ref,
    };
}

fn lowerImageBuiltin(
    allocator: std.mem.Allocator,
    ctx: *GlslContext,
    name: string,
    args: []const Handle(Expression),
    span: Span,
    body: *Block,
): BuiltinCallResult! {
    if (args.len == 0) {
        return .NotBuiltin;
    }
    const img_expr = args[0];
    const img_inner = derefTypeInner(try ctx.resolveTypeInner(allocator, img_expr, span), &ctx.module.types);

    if (std.mem.eql(u8, name, "imageSize")) {
        const q = try ctx.addExpression(allocator, .ImageQuery {
            image: img_expr,
            query: .Size { level: null },
        }, span, body);
        return .Value(try ctx.explicitConversion(allocator, q, span, Scalar.I32, body));
    }
    if (std.mem.eql(u8, name, "imageLoad")) {
        if (args.len < 2) {
            try ctx.errors.append(allocator, GlslError.semantic("imageLoad expects 2 arguments", span));
            return .Void;
        }
        const raw_coord = try ctx.loadIfPointer(allocator, args[1], span, body);
        const split = try splitTextureCoord(allocator, ctx, img_inner, raw_coord, false, span, body);
        const h = try ctx.addExpression(allocator, .ImageLoad {
            image: img_expr,
            coordinate: split.coord,
            array_index: split.array_index,
            sample: null,
            level: null,
        }, span, body);
        return .Value(h);
    }
    if (std.mem.eql(u8, name, "imageStore")) {
        if (args.len < 3) {
            try ctx.errors.append(allocator, GlslError.semantic("imageStore expects 3 arguments", span));
            return .Void;
        }
        const raw_coord = try ctx.loadIfPointer(allocator, args[1], span, body);
        const split = try splitTextureCoord(allocator, ctx, img_inner, raw_coord, false, span, body);
        const value = try ctx.loadIfPointer(allocator, args[2], span, body);
        try ctx.emitRestart(allocator, body, span);
        try body.push(allocator, .ImageStore {
            image: img_expr,
            coordinate: split.coord,
            array_index: split.array_index,
            value: value,
        }, span);
        return .Void;
    }

    // imageAtomic*
    const atomic_fun: AtomicFunction? = blk: {
        if (std.mem.eql(u8, name, "imageAtomicAdd")) break :blk .Add;
        if (std.mem.eql(u8, name, "imageAtomicMin")) break :blk .Min;
        if (std.mem.eql(u8, name, "imageAtomicMax")) break :blk .Max;
        if (std.mem.eql(u8, name, "imageAtomicAnd")) break :blk .And;
        if (std.mem.eql(u8, name, "imageAtomicOr")) break :blk .InclusiveOr;
        if (std.mem.eql(u8, name, "imageAtomicXor")) break :blk .ExclusiveOr;
        if (std.mem.eql(u8, name, "imageAtomicExchange")) break :blk .Exchange { compare: null };
        if (std.mem.eql(u8, name, "imageAtomicCompSwap") && args.len >= 4) {
            const cmp = try ctx.loadIfPointer(allocator, args[2], span, body);
            break :blk .Exchange { compare: cmp };
        }
        break :blk null;
    };
    if (af := atomic_fun) {
        if (args.len < 3) {
            try ctx.errors.append(allocator, GlslError.semantic("imageAtomic expects at least 3 arguments", span));
            return .Void;
        }
        const raw_coord = try ctx.loadIfPointer(allocator, args[1], span, body);
        const split = try splitTextureCoord(allocator, ctx, img_inner, raw_coord, false, span, body);
        const val_idx: usize = if (std.mem.eql(u8, name, "imageAtomicCompSwap")) 3 else 2;
        const val = try ctx.loadIfPointer(allocator, args[val_idx], span, body);
        try ctx.emitRestart(allocator, body, span);
        try body.push(allocator, .ImageAtomic {
            image: img_expr,
            coordinate: split.coord,
            array_index: split.array_index,
            fun: af,
            value: val,
        }, span);
        return .Void;
    }

    return .NotBuiltin;
}

fn lowerAtomicBuiltin(
    allocator: std.mem.Allocator,
    ctx: *GlslContext,
    name: string,
    args: []const Handle(Expression),
    span: Span,
    body: *Block,
): BuiltinCallResult! {
    const atomic_fun: AtomicFunction? = blk: {
        if (std.mem.eql(u8, name, "atomicAdd")) break :blk .Add;
        if (std.mem.eql(u8, name, "atomicMin")) break :blk .Min;
        if (std.mem.eql(u8, name, "atomicMax")) break :blk .Max;
        if (std.mem.eql(u8, name, "atomicAnd")) break :blk .And;
        if (std.mem.eql(u8, name, "atomicOr")) break :blk .InclusiveOr;
        if (std.mem.eql(u8, name, "atomicXor")) break :blk .ExclusiveOr;
        if (std.mem.eql(u8, name, "atomicExchange")) break :blk .Exchange { compare: null };
        if (std.mem.eql(u8, name, "atomicCompSwap") && args.len >= 3) {
            const cmp = try ctx.loadIfPointer(allocator, args[1], span, body);
            break :blk .Exchange { compare: cmp };
        }
        break :blk null;
    };
    const af = atomic_fun ?? return .NotBuiltin;
    if (args.len < 2) {
        try ctx.errors.append(allocator, GlslError.semantic("atomic builtin expects at least 2 arguments", span));
        return .Void;
    }
    const ptr_expr = args[0];
    const is_cas = std.mem.eql(u8, name, "atomicCompSwap");
    const val = try ctx.loadIfPointer(allocator, args[if (is_cas) 2 else 1], span, body);
    const val_ty = try ctx.resolveTypeHandle(allocator, val, span);

    try ctx.emitRestart(allocator, body, span);
    const res_expr = try ctx.function.expressions.append(allocator, .AtomicResult {
        ty: val_ty,
        comparison: false,
    }, span);
    try body.push(allocator, .Atomic {
        pointer: ptr_expr,
        fun: af,
        value: val,
        result: res_expr,
    }, span);
    ctx.emitter.start(&ctx.function.expressions);
    return .Value(res_expr);
}

fn lowerSubgroupBuiltin(
    allocator: std.mem.Allocator,
    ctx: *GlslContext,
    name: string,
    args: []const Handle(Expression),
    span: Span,
    body: *Block,
): BuiltinCallResult! {
    if (std.mem.eql(u8, name, "subgroupBarrier")) {
        try ctx.emitRestart(allocator, body, span);
        try body.push(allocator, .ControlBarrier(Barrier.SUB_GROUP), span);
        return .Void;
    }
    if (std.mem.startsWith(u8, name, "subgroupMemoryBarrier")) {
        try ctx.emitRestart(allocator, body, span);
        try body.push(allocator, .MemoryBarrier(Barrier.SUB_GROUP), span);
        return .Void;
    }
    if (std.mem.eql(u8, name, "subgroupBallot")) {
        const pred: Handle(Expression)? = if (args.len >= 1) try ctx.loadIfPointer(allocator, args[0], span, body) else null;
        try ctx.emitRestart(allocator, body, span);
        const res = try ctx.function.expressions.append(allocator, .SubgroupBallotResult, span);
        try body.push(allocator, .SubgroupBallot { result: res, predicate: pred }, span);
        ctx.emitter.start(&ctx.function.expressions);
        return .Value(res);
    }
    if (std.mem.eql(u8, name, "subgroupBallotFindLSB") || std.mem.eql(u8, name, "subgroupBallotFindMSB")) {
        if (args.len < 1) return .Void;
        const arg = try ctx.loadIfPointer(allocator, args[0], span, body);
        const u32_ty = try ctx.internScalar(allocator, Scalar.U32, span);
        const order: BallotFindBitOrder = if (std.mem.eql(u8, name, "subgroupBallotFindLSB")) .Lsb else .Msb;
        try ctx.emitRestart(allocator, body, span);
        const res = try ctx.function.expressions.append(allocator, .SubgroupOperationResult { ty: u32_ty }, span);
        try body.push(allocator, .SubgroupBallotFindBit { order: order, argument: arg, result: res }, span);
        ctx.emitter.start(&ctx.function.expressions);
        return .Value(res);
    }

    // Subgroup gather / broadcast / shuffle / quad
    if (std.mem.eql(u8, name, "subgroupBroadcastFirst") && args.len >= 1) {
        return try emitSubgroupGather(allocator, ctx, .BroadcastFirst, args[0], span, body);
    }
    if (std.mem.eql(u8, name, "subgroupBroadcast") && args.len >= 2) {
        const id = try ctx.loadIfPointer(allocator, args[1], span, body);
        return try emitSubgroupGather(allocator, ctx, .Broadcast(id), args[0], span, body);
    }
    if (std.mem.eql(u8, name, "subgroupShuffle") && args.len >= 2) {
        const id = try ctx.loadIfPointer(allocator, args[1], span, body);
        return try emitSubgroupGather(allocator, ctx, .Shuffle(id), args[0], span, body);
    }
    if (std.mem.eql(u8, name, "subgroupShuffleXor") && args.len >= 2) {
        const id = try ctx.loadIfPointer(allocator, args[1], span, body);
        return try emitSubgroupGather(allocator, ctx, .ShuffleXor(id), args[0], span, body);
    }
    if (std.mem.eql(u8, name, "subgroupShuffleUp") && args.len >= 2) {
        const id = try ctx.loadIfPointer(allocator, args[1], span, body);
        return try emitSubgroupGather(allocator, ctx, .ShuffleUp(id), args[0], span, body);
    }
    if (std.mem.eql(u8, name, "subgroupShuffleDown") && args.len >= 2) {
        const id = try ctx.loadIfPointer(allocator, args[1], span, body);
        return try emitSubgroupGather(allocator, ctx, .ShuffleDown(id), args[0], span, body);
    }
    if (std.mem.eql(u8, name, "subgroupQuadBroadcast") && args.len >= 2) {
        const id = try ctx.loadIfPointer(allocator, args[1], span, body);
        return try emitSubgroupGather(allocator, ctx, .QuadBroadcast(id), args[0], span, body);
    }
    if (std.mem.eql(u8, name, "subgroupQuadSwapHorizontal") && args.len >= 1) {
        return try emitSubgroupGather(allocator, ctx, .QuadSwap(.X), args[0], span, body);
    }
    if (std.mem.eql(u8, name, "subgroupQuadSwapVertical") && args.len >= 1) {
        return try emitSubgroupGather(allocator, ctx, .QuadSwap(.Y), args[0], span, body);
    }
    if (std.mem.eql(u8, name, "subgroupQuadSwapDiagonal") && args.len >= 1) {
        return try emitSubgroupGather(allocator, ctx, .QuadSwap(.Diagonal), args[0], span, body);
    }

    // Subgroup collective operations (reduce, inclusive scan, exclusive scan)
    if (args.len >= 1) {
        if (spec := parseSubgroupCollective(name)) {
            const arg = try ctx.loadIfPointer(allocator, args[0], span, body);
            const ty = try ctx.resolveTypeHandle(allocator, arg, span);
            try ctx.emitRestart(allocator, body, span);
            const res = try ctx.function.expressions.append(allocator, .SubgroupOperationResult { ty: ty }, span);
            try body.push(allocator, .SubgroupCollectiveOperation {
                op: spec.op,
                collective_op: spec.collective,
                argument: arg,
                result: res,
            }, span);
            ctx.emitter.start(&ctx.function.expressions);
            return .Value(res);
        }
    }

    return .NotBuiltin;
}

fn emitSubgroupGather(
    allocator: std.mem.Allocator,
    ctx: *GlslContext,
    mode: GatherMode,
    raw_arg: Handle(Expression),
    span: Span,
    body: *Block,
): BuiltinCallResult! {
    const arg = try ctx.loadIfPointer(allocator, raw_arg, span, body);
    const ty = try ctx.resolveTypeHandle(allocator, arg, span);
    try ctx.emitRestart(allocator, body, span);
    const res = try ctx.function.expressions.append(allocator, .SubgroupOperationResult { ty: ty }, span);
    try body.push(allocator, .SubgroupGather {
        mode: mode,
        argument: arg,
        result: res,
    }, span);
    ctx.emitter.start(&ctx.function.expressions);
    return .Value(res);
}

struct SubgroupCollectiveSpec {
    op: SubgroupOperation,
    collective: CollectiveOperation,
}

fn parseSubgroupCollective(name: string): SubgroupCollectiveSpec? {
    if (std.mem.eql(u8, name, "subgroupAll")) return SubgroupCollectiveSpec{ op: .All, collective: .Reduce };
    if (std.mem.eql(u8, name, "subgroupAny")) return SubgroupCollectiveSpec{ op: .Any, collective: .Reduce };
    if (std.mem.eql(u8, name, "subgroupAdd")) return SubgroupCollectiveSpec{ op: .Add, collective: .Reduce };
    if (std.mem.eql(u8, name, "subgroupMul")) return SubgroupCollectiveSpec{ op: .Mul, collective: .Reduce };
    if (std.mem.eql(u8, name, "subgroupMin")) return SubgroupCollectiveSpec{ op: .Min, collective: .Reduce };
    if (std.mem.eql(u8, name, "subgroupMax")) return SubgroupCollectiveSpec{ op: .Max, collective: .Reduce };
    if (std.mem.eql(u8, name, "subgroupAnd")) return SubgroupCollectiveSpec{ op: .And, collective: .Reduce };
    if (std.mem.eql(u8, name, "subgroupOr")) return SubgroupCollectiveSpec{ op: .Or, collective: .Reduce };
    if (std.mem.eql(u8, name, "subgroupXor")) return SubgroupCollectiveSpec{ op: .Xor, collective: .Reduce };

    if (std.mem.eql(u8, name, "subgroupInclusiveAdd")) return SubgroupCollectiveSpec{ op: .Add, collective: .InclusiveScan };
    if (std.mem.eql(u8, name, "subgroupInclusiveMul")) return SubgroupCollectiveSpec{ op: .Mul, collective: .InclusiveScan };
    if (std.mem.eql(u8, name, "subgroupInclusiveMin")) return SubgroupCollectiveSpec{ op: .Min, collective: .InclusiveScan };
    if (std.mem.eql(u8, name, "subgroupInclusiveMax")) return SubgroupCollectiveSpec{ op: .Max, collective: .InclusiveScan };
    if (std.mem.eql(u8, name, "subgroupInclusiveAnd")) return SubgroupCollectiveSpec{ op: .And, collective: .InclusiveScan };
    if (std.mem.eql(u8, name, "subgroupInclusiveOr")) return SubgroupCollectiveSpec{ op: .Or, collective: .InclusiveScan };
    if (std.mem.eql(u8, name, "subgroupInclusiveXor")) return SubgroupCollectiveSpec{ op: .Xor, collective: .InclusiveScan };

    if (std.mem.eql(u8, name, "subgroupExclusiveAdd")) return SubgroupCollectiveSpec{ op: .Add, collective: .ExclusiveScan };
    if (std.mem.eql(u8, name, "subgroupExclusiveMul")) return SubgroupCollectiveSpec{ op: .Mul, collective: .ExclusiveScan };
    if (std.mem.eql(u8, name, "subgroupExclusiveMin")) return SubgroupCollectiveSpec{ op: .Min, collective: .ExclusiveScan };
    if (std.mem.eql(u8, name, "subgroupExclusiveMax")) return SubgroupCollectiveSpec{ op: .Max, collective: .ExclusiveScan };
    if (std.mem.eql(u8, name, "subgroupExclusiveAnd")) return SubgroupCollectiveSpec{ op: .And, collective: .ExclusiveScan };
    if (std.mem.eql(u8, name, "subgroupExclusiveOr")) return SubgroupCollectiveSpec{ op: .Or, collective: .ExclusiveScan };
    if (std.mem.eql(u8, name, "subgroupExclusiveXor")) return SubgroupCollectiveSpec{ op: .Xor, collective: .ExclusiveScan };

    return null;
}
