// Expression, statement, block, and function-level validation.
// Ported from `naga-31.0.1/src/valid/{expression,function}.rs`.

const std = @import("std");
import { Span } from "./span.cp";
import { Handle, Range, Arena, UniqueArena, HandleSet, HandleVec } from "./arena.cp";
import {
    Type,
    TypeInner,
    Scalar,
    ScalarKind,
    VectorSize,
    AddressSpace,
    StorageAccess,
    ImageDimension,
    ImageClass,
    StorageFormat,
    ArraySize,
} from "./ir_types.cp";
import {
    Literal,
    Constant,
    Override,
    GlobalVariable,
    LocalVariable,
    Expression,
    UnaryOperator,
    BinaryOperator,
    AtomicFunction,
    RelationalFunction,
    MathFunction,
    SampleLevel,
    ImageQuery,
    SwizzleComponent,
    GatherMode,
    SubgroupOperation,
    CollectiveOperation,
    BallotFindBitOrder,
} from "./ir_expr.cp";
import {
    ShaderStage,
    Barrier,
    Block,
    Statement,
    SwitchValue,
    SwitchCase,
    RayQueryFunction,
    RayPipelineFunction,
    HitObjectFunction,
    Function,
    Module,
} from "./ir_stmt.cp";
import { TypeResolution } from "./proc_typifier.cp";
import { compareTypes } from "./proc_emitter.cp";
import {
    ValidationFlags,
    Capabilities,
    TypeFlags,
    ShaderStages,
    FunctionInfo,
} from "./valid_types.cp";
import { ComposeError, validateCompose } from "./valid_interface.cp";
import { expressionNeedsPreEmit } from "./back_pipeline_constants.cp";

// ============================================================================
// Part 1: Expression & Literal Validation (`valid/expression.rs`)
// ============================================================================

/// Error returned when validating a `Literal`.
/// Mirrors `naga::valid::expression::LiteralError`.
pub enum LiteralError: u8 {
    NaN,
    Infinity,
    UnsupportedF64,
    UnsupportedF16,
    UnsupportedI64,
    UnsupportedU64,
    AbstractNotAllowed,

    fn message(): string {
        return switch (_) {
            .NaN => "Float literal is NaN",
            .Infinity => "Float literal is infinite",
            .UnsupportedF64 => "f64 literal requires FLOAT64 capability",
            .UnsupportedF16 => "f16 literal requires SHADER_FLOAT16 capability",
            .UnsupportedI64 => "i64 literal requires SHADER_INT64 capability",
            .UnsupportedU64 => "u64 literal requires SHADER_INT64 capability",
            .AbstractNotAllowed => "Abstract literal is not allowed in runtime expression",
        };
    }
}

/// Error returned when validating a constant/override expression.
/// Mirrors `naga::valid::expression::ConstExpressionError`.
pub enum ConstExpressionError {
    NonConstOrOverrideSpecific,
    Compose: ComposeError,
    SplatScalarOnly,
    InvalidSplatType: Handle(Expression),
    InvalidSwizzle,
    InvalidCastArgument,
    InvalidUnaryOperandType,
    InvalidBinaryOperandTypes,
    InvalidSelectTypes,
    InvalidAccess,
    Literal: LiteralError,
    UnsupportedCapability: Capabilities,
}

/// Detailed expression validation error.
/// Mirrors `naga::valid::expression::ExpressionError`.
pub enum ExprValidationError {
    DoesntExist,
    NotInScope,
    InvalidBaseType: Handle(Expression),
    InvalidIndexType: Handle(Expression),
    NegativeIndex: i64,
    IndexOutOfBounds: {
        handle: Handle(Expression),
        index: u32,
    },
    FunctionArgumentDoesntExist: u32,
    InvalidPointerType: Handle(Expression),
    InvalidArrayType: Handle(Expression),
    InvalidRayQueryType: Handle(Expression),
    InvalidSplatType: Handle(Expression),
    InvalidVectorType: Handle(Expression),
    InvalidSwizzleSubindices: Handle(Expression),
    Compose: ComposeError,
    InvalidImageClass: Handle(Expression),
    InvalidImageCoordinateType: Handle(Expression),
    InvalidImageArrayIndexType: Handle(Expression),
    InvalidImageLevelType: Handle(Expression),
    InvalidImageSampleType: Handle(Expression),
    InvalidImageOffsetType: Handle(Expression),
    InvalidImageDepthRefType: Handle(Expression),
    InvalidSamplerType: Handle(Expression),
    InvalidGatherComponent,
    InvalidGatherDimension,
    InvalidImageQuery: Handle(Expression),
    InvalidUnaryOperandType: {
        op: UnaryOperator,
        expr: Handle(Expression),
    },
    InvalidBinaryOperandTypes: {
        op: BinaryOperator,
        left: Handle(Expression),
        right: Handle(Expression),
    },
    InvalidSelectTypes,
    InvalidDerivativeType: Handle(Expression),
    InvalidRelationalArgument: Handle(Expression),
    InvalidMathArgumentCount: {
        fun: MathFunction,
        expected: usize,
        actual: usize,
    },
    InvalidMathArgumentType: {
        fun: MathFunction,
        arg: Handle(Expression),
    },
    InvalidCastArgument: Handle(Expression),
    InvalidBitcastSizeMismatch: Handle(Expression),
    InvalidBitcastType: Handle(Expression),
    MissingCapability: Capabilities,
    Literal: LiteralError,
    ExpectedConstExpression,
    UnsupportedExpression,
}

pub err ExprValidationErr {
    InvalidLiteral,
    InvalidConstExpression,
    InvalidExpression,
    MissingCapability,
    OutOfMemory,
}

const OptLiteralError = LiteralError?;

/// Validates a `Literal` against NaN/Inf and required `Capabilities`.
/// Mirrors `Validator::validate_literal`.
pub fn validateLiteral(
    lit: Literal,
    capabilities: Capabilities,
    allow_abstract: bool,
    err_out: *OptLiteralError,
): ExprValidationErr!void {
    switch (lit) {
        .F64(v) => {
            if (!capabilities.contains(Capabilities.FLOAT64)) {
                err_out.* = .UnsupportedF64;
                return error.MissingCapability;
            }
            if (std.math.isNan(v)) {
                err_out.* = .NaN;
                return error.InvalidLiteral;
            }
            if (std.math.isInf(v)) {
                err_out.* = .Infinity;
                return error.InvalidLiteral;
            }
        },
        .F32(v) => {
            if (std.math.isNan(v)) {
                err_out.* = .NaN;
                return error.InvalidLiteral;
            }
            if (std.math.isInf(v)) {
                err_out.* = .Infinity;
                return error.InvalidLiteral;
            }
        },
        .F16(v) => {
            if (!capabilities.contains(Capabilities.SHADER_FLOAT16)) {
                err_out.* = .UnsupportedF16;
                return error.MissingCapability;
            }
            if (std.math.isNan(v)) {
                err_out.* = .NaN;
                return error.InvalidLiteral;
            }
            if (std.math.isInf(v)) {
                err_out.* = .Infinity;
                return error.InvalidLiteral;
            }
        },
        .I64 => {
            if (!capabilities.contains(Capabilities.SHADER_INT64)) {
                err_out.* = .UnsupportedI64;
                return error.MissingCapability;
            }
        },
        .U64 => {
            if (!capabilities.contains(Capabilities.SHADER_INT64)) {
                err_out.* = .UnsupportedU64;
                return error.MissingCapability;
            }
        },
        .AbstractInt => {
            if (!allow_abstract) {
                err_out.* = .AbstractNotAllowed;
                return error.InvalidLiteral;
            }
        },
        .AbstractFloat(v) => {
            if (!allow_abstract) {
                err_out.* = .AbstractNotAllowed;
                return error.InvalidLiteral;
            }
            if (std.math.isNan(v)) {
                err_out.* = .NaN;
                return error.InvalidLiteral;
            }
            if (std.math.isInf(v)) {
                err_out.* = .Infinity;
                return error.InvalidLiteral;
            }
        },
        .U32 | .I32 | .U16 | .I16 | .Bool => {},
    }
}

/// Validates a global constant/override expression in `module.global_expressions`.
/// Mirrors `Validator::validate_const_expression`.
const OptConstExpressionError = ConstExpressionError?;

pub fn validateConstExpression(
    module: *const Module,
    handle: Handle(Expression),
    capabilities: Capabilities,
    err_out: *OptConstExpressionError,
): ExprValidationErr!void {
    if (handle.index() >= module.global_expressions.len()) {
        err_out.* = .NonConstOrOverrideSpecific;
        return error.InvalidConstExpression;
    }
    const expr = module.global_expressions.get(handle);
    let non_const = false;
    switch (expr) {
        .Literal(lit) => {
            let lit_err: LiteralError? = null;
            validateLiteral(lit, capabilities, true, &lit_err) catch e => {
                if (le := lit_err) err_out.* = .Literal(le);
                return e;
            };
        },
        .Constant | .Override | .ZeroValue => {},
        .Compose { ty, components } => {
            if (ty.index() >= module.types.len()) {
                err_out.* = .Compose(.Type(ty));
                return error.InvalidConstExpression;
            }
            for (c of components) {
                if (c.index() >= handle.index()) {
                    err_out.* = .NonConstOrOverrideSpecific;
                    return error.InvalidConstExpression;
                }
            }
        },
        .Splat { value } => {
            if (value.index() >= handle.index()) {
                err_out.* = .InvalidSplatType(value);
                return error.InvalidConstExpression;
            }
        },
        .Swizzle { vector } => {
            if (vector.index() >= handle.index()) {
                err_out.* = .InvalidSwizzle;
                return error.InvalidConstExpression;
            }
        },
        .Access { base, index } => {
            if (base.index() >= handle.index() || index.index() >= handle.index()) {
                err_out.* = .InvalidAccess;
                return error.InvalidConstExpression;
            }
        },
        .AccessIndex { base } => {
            if (base.index() >= handle.index()) {
                err_out.* = .InvalidAccess;
                return error.InvalidConstExpression;
            }
        },
        .Unary { expr: sub } => {
            if (sub.index() >= handle.index()) {
                err_out.* = .InvalidUnaryOperandType;
                return error.InvalidConstExpression;
            }
        },
        .Binary { left, right } => {
            if (left.index() >= handle.index() || right.index() >= handle.index()) {
                err_out.* = .InvalidBinaryOperandTypes;
                return error.InvalidConstExpression;
            }
        },
        .Select { condition, accept, reject } => {
            if (condition.index() >= handle.index() || accept.index() >= handle.index() || reject.index() >= handle.index()) {
                err_out.* = .InvalidSelectTypes;
                return error.InvalidConstExpression;
            }
        },
        .Relational { argument } => {
            if (argument.index() >= handle.index()) {
                err_out.* = .NonConstOrOverrideSpecific;
                return error.InvalidConstExpression;
            }
        },
        .Math { arg, arg1, arg2, arg3 } => {
            if (arg.index() >= handle.index()) {
                err_out.* = .NonConstOrOverrideSpecific;
                return error.InvalidConstExpression;
            }
            if (a1 := arg1) {
                if (a1.index() >= handle.index()) {
                    err_out.* = .NonConstOrOverrideSpecific;
                    return error.InvalidConstExpression;
                }
            }
            if (a2 := arg2) {
                if (a2.index() >= handle.index()) {
                    err_out.* = .NonConstOrOverrideSpecific;
                    return error.InvalidConstExpression;
                }
            }
            if (a3 := arg3) {
                if (a3.index() >= handle.index()) {
                    err_out.* = .NonConstOrOverrideSpecific;
                    return error.InvalidConstExpression;
                }
            }
        },
        .As { expr: sub } => {
            if (sub.index() >= handle.index()) {
                err_out.* = .InvalidCastArgument;
                return error.InvalidConstExpression;
            }
        },
        .Bitcast { expr: sub } => {
            if (sub.index() >= handle.index()) {
                err_out.* = .InvalidCastArgument;
                return error.InvalidConstExpression;
            }
        },
        else => {
            non_const = true;
        },
    }
    if (non_const) {
        err_out.* = .NonConstOrOverrideSpecific;
        return error.InvalidConstExpression;
    }
}

/// Expression validator covering all `Expression` variants and computing stage restrictions.
/// Mirrors `Validator::validate_expression` in `naga-31.0.1/src/valid/expression.rs`.
pub struct ExpressionValidator {
    capabilities: Capabilities,
    last_error: ExprValidationError? = null,

    static fn init(capabilities: Capabilities): ExpressionValidator {
        return ExpressionValidator{
            capabilities: capabilities,
            last_error: null,
        };
    }

    fn resolveExpr(
        *_,
        resolved: *const HandleVec(Expression, TypeResolution),
        h: Handle(Expression),
    ): ExprValidationErr!TypeResolution {
        if (r := resolved.get(h)) {
            return r;
        }
        _.last_error = .DoesntExist;
        return error.InvalidExpression;
    }

    /// Validates `expr` at `handle` inside `func` and returns the `ShaderStages` where it is valid.
    fn validateExpression(
        *_,
        allocator: std.mem.Allocator,
        module: *const Module,
        func: *const Function,
        handle: Handle(Expression),
        resolved: *const HandleVec(Expression, TypeResolution),
        type_flags: *const HandleVec(Type, TypeFlags),
    ): ExprValidationErr!ShaderStages {
        _.last_error = null;
        if (handle.index() >= func.expressions.len()) {
            _.last_error = .DoesntExist;
            return error.InvalidExpression;
        }
        const expr = func.expressions.get(handle);
        let stages = ShaderStages.ALL;

        switch (expr) {
            .Literal(lit) => {
                let lit_err: LiteralError? = null;
                validateLiteral(lit, _.capabilities, false, &lit_err) catch e => {
                    if (le := lit_err) _.last_error = .Literal(le);
                    return e;
                };
            },
            .Constant(ch) => {
                if (ch.index() >= module.constants.len()) {
                    _.last_error = .DoesntExist;
                    return error.InvalidExpression;
                }
            },
            .Override(oh) => {
                if (oh.index() >= module.overrides.len()) {
                    _.last_error = .DoesntExist;
                    return error.InvalidExpression;
                }
            },
            .ZeroValue(ty) => {
                if (ty.index() >= module.types.len()) {
                    _.last_error = .DoesntExist;
                    return error.InvalidExpression;
                }
                if (tf := type_flags.get(ty)) {
                    if (!tf.contains(TypeFlags.CONSTRUCTIBLE)) {
                        _.last_error = .Compose(.Type(ty));
                        return error.InvalidExpression;
                    }
                }
            },
            .Compose { ty, components } => {
                let comp_res = std.ArrayListUnmanaged(TypeResolution).empty;
                defer comp_res.deinit(allocator);
                for (c of components) {
                    const r = try _.resolveExpr(resolved, c);
                    comp_res.append(allocator, r) catch return error.OutOfMemory;
                }
                let ce: ComposeError? = null;
                validateCompose(ty, &module.types, comp_res.items, &ce) catch {
                    if (err_val := ce) _.last_error = .Compose(err_val);
                    return error.InvalidExpression;
                };
            },
            .Access { base, index } => {
                try _.validateAccess(module, resolved, base, index);
            },
            .AccessIndex { base, index } => {
                try _.validateAccessIndex(module, resolved, base, index);
            },
            .Splat { value } => {
                if (val_res := resolved.get(value)) {
                    if (val_res.innerWith(&module.types) != .Scalar) {
                        _.last_error = .InvalidSplatType(value);
                        return error.InvalidExpression;
                    }
                } else {
                    _.last_error = .DoesntExist;
                    return error.InvalidExpression;
                }
            },
            .Swizzle { size, vector, pattern } => {
                if (vec_res := resolved.get(vector)) {
                    let ok_vec = false;
                    switch (vec_res.innerWith(&module.types)) {
                        .Vector { size: src_size } => {
                            ok_vec = true;
                            let i: usize = 0;
                            while (i < size.asUsize()) {
                                if (pattern[i].index() >= src_size.asUsize()) {
                                    _.last_error = .InvalidSwizzleSubindices(vector);
                                    return error.InvalidExpression;
                                }
                                i += 1;
                            }
                        },
                        else => {},
                    }
                    if (!ok_vec) {
                        _.last_error = .InvalidVectorType(vector);
                        return error.InvalidExpression;
                    }
                } else {
                    _.last_error = .DoesntExist;
                    return error.InvalidExpression;
                }
            },
            .FunctionArgument(idx) => {
                if (usize(idx) >= func.arguments.items.len) {
                    _.last_error = .FunctionArgumentDoesntExist(idx);
                    return error.InvalidExpression;
                }
            },
            .GlobalVariable(gh) => {
                if (gh.index() >= module.global_variables.len()) {
                    _.last_error = .DoesntExist;
                    return error.InvalidExpression;
                }
            },
            .LocalVariable(lh) => {
                if (lh.index() >= func.local_variables.len()) {
                    _.last_error = .DoesntExist;
                    return error.InvalidExpression;
                }
            },
            .Load { pointer } => {
                try _.validateLoad(module, resolved, type_flags, pointer);
            },
            .ImageSample { image, sampler, gather, coordinate, array_index, offset, level, depth_ref } => {
                stages = try _.validateImageSample(
                    module,
                    resolved,
                    image,
                    sampler,
                    gather,
                    coordinate,
                    array_index,
                    offset,
                    level,
                    depth_ref,
                );
            },
            .ImageLoad { image, coordinate, array_index, sample, level } => {
                try _.validateImageLoad(module, resolved, image, coordinate, array_index, sample, level);
            },
            .ImageQuery { image, query } => {
                try _.validateImageQuery(module, resolved, image, query);
            },
            .Unary { op, expr: sub } => {
                try _.validateUnary(module, resolved, op, sub);
            },
            .Binary { op, left, right } => {
                try _.validateBinary(module, resolved, op, left, right);
            },
            .Select { condition, accept, reject } => {
                try _.validateSelect(module, resolved, condition, accept, reject);
            },
            .Derivative { expr: sub } => {
                if (sub_res := resolved.get(sub)) {
                    const sub_inner = sub_res.innerWith(&module.types);
                    const ok = switch (sub_inner) {
                        .Scalar(sc) => sc.kind == .Float,
                        .Vector { scalar } => scalar.kind == .Float,
                        else => false,
                    };
                    if (!ok) {
                        _.last_error = .InvalidDerivativeType(sub);
                        return error.InvalidExpression;
                    }
                    stages = ShaderStages.FRAGMENT;
                } else {
                    _.last_error = .DoesntExist;
                    return error.InvalidExpression;
                }
            },
            .Relational { fun, argument } => {
                try _.validateRelational(module, resolved, fun, argument);
            },
            .Math { fun, arg, arg1, arg2, arg3 } => {
                try _.validateMath(module, resolved, fun, arg, arg1, arg2, arg3);
            },
            .As { expr: sub, target } => {
                try _.validateAs(module, resolved, sub, target);
            },
            .Bitcast { expr: sub, ty } => {
                try _.validateBitcast(module, resolved, sub, ty);
            },
            .ArrayLength(ptr) => {
                try _.validateArrayLength(module, resolved, ptr);
            },
            .RayQueryProceedResult => {
                if (!_.capabilities.contains(Capabilities.RAY_QUERY)) {
                    _.last_error = .MissingCapability(Capabilities.RAY_QUERY);
                    return error.MissingCapability;
                }
            },
            .RayQueryGetIntersection { query } => {
                if (!_.capabilities.contains(Capabilities.RAY_QUERY)) {
                    _.last_error = .MissingCapability(Capabilities.RAY_QUERY);
                    return error.MissingCapability;
                }
                try _.validateRayQueryHandle(module, resolved, query);
            },
            .RayQueryVertexPositions { query } => {
                if (!_.capabilities.contains(Capabilities.RAY_QUERY_VERTEX_RETURN)) {
                    _.last_error = .MissingCapability(Capabilities.RAY_QUERY_VERTEX_RETURN);
                    return error.MissingCapability;
                }
                try _.validateRayQueryHandle(module, resolved, query);
            },
            .SubgroupBallotResult | .SubgroupOperationResult => {
                if (!_.capabilities.contains(Capabilities.SUBGROUP)) {
                    _.last_error = .MissingCapability(Capabilities.SUBGROUP);
                    return error.MissingCapability;
                }
            },
            .HitObjectQuery { hit_object } => {
                if (!_.capabilities.contains(Capabilities.RAY_HIT_VERTEX_POSITION)) {
                    _.last_error = .MissingCapability(Capabilities.RAY_HIT_VERTEX_POSITION);
                    return error.MissingCapability;
                }
                if (resolved.get(hit_object) == null) {
                    _.last_error = .DoesntExist;
                    return error.InvalidExpression;
                }
            },
            .CooperativeLoad { data } => {
                if (!_.capabilities.contains(Capabilities.COOPERATIVE_MATRIX)) {
                    _.last_error = .MissingCapability(Capabilities.COOPERATIVE_MATRIX);
                    return error.MissingCapability;
                }
                if (resolved.get(data.pointer) == null || resolved.get(data.stride) == null) {
                    _.last_error = .DoesntExist;
                    return error.InvalidExpression;
                }
            },
            .CooperativeMultiplyAdd { a, b, c } => {
                if (!_.capabilities.contains(Capabilities.COOPERATIVE_MATRIX)) {
                    _.last_error = .MissingCapability(Capabilities.COOPERATIVE_MATRIX);
                    return error.MissingCapability;
                }
                if (resolved.get(a) == null || resolved.get(b) == null || resolved.get(c) == null) {
                    _.last_error = .DoesntExist;
                    return error.InvalidExpression;
                }
            },
            .CallResult | .AtomicResult | .WorkGroupUniformLoadResult => {},
        }

        return stages;
    }

    fn validateAccess(
        *_,
        module: *const Module,
        resolved: *const HandleVec(Expression, TypeResolution),
        base: Handle(Expression),
        index: Handle(Expression),
    ): ExprValidationErr!void {
        const base_res = try _.resolveExpr(resolved, base);
        const idx_res = try _.resolveExpr(resolved, index);
        const idx_inner = idx_res.innerWith(&module.types);
        const idx_ok = switch (idx_inner) {
            .Scalar(sc) => sc.isInt(),
            else => false,
        };
        if (!idx_ok) {
            _.last_error = .InvalidIndexType(index);
            return error.InvalidExpression;
        }
        if (!isDynamicallyIndexable(base_res.innerWith(&module.types), &module.types)) {
            _.last_error = .InvalidBaseType(base);
            return error.InvalidExpression;
        }
    }

    fn validateAccessIndex(
        *_,
        module: *const Module,
        resolved: *const HandleVec(Expression, TypeResolution),
        base: Handle(Expression),
        index: u32,
    ): ExprValidationErr!void {
        const base_res = try _.resolveExpr(resolved, base);
        let target = base_res.innerWith(&module.types);
        switch (target) {
            .Pointer { base: pbase } => {
                if (pbase.index() < module.types.len()) {
                    target = module.types.get(pbase).inner;
                }
            },
            else => {},
        }
        let valid_base = true;
        let out_of_bounds = false;
        switch (target) {
            .Vector { size } => {
                if (usize(index) >= size.asUsize()) out_of_bounds = true;
            },
            .Matrix { columns } => {
                if (usize(index) >= columns.asUsize()) out_of_bounds = true;
            },
            .Array { size } => {
                if (clen := size.constantLen()) {
                    if (index >= clen) out_of_bounds = true;
                }
            },
            .BindingArray { size } => {
                if (clen := size.constantLen()) {
                    if (index >= clen) out_of_bounds = true;
                }
            },
            .Struct { members } => {
                if (usize(index) >= members.len) out_of_bounds = true;
            },
            .ValuePointer { size } => {
                if (vs := size) {
                    if (usize(index) >= vs.asUsize()) out_of_bounds = true;
                } else {
                    valid_base = false;
                }
            },
            else => {
                valid_base = false;
            },
        }
        if (!valid_base) {
            _.last_error = .InvalidBaseType(base);
            return error.InvalidExpression;
        }
        if (out_of_bounds) {
            _.last_error = .IndexOutOfBounds { handle: base, index: index };
            return error.InvalidExpression;
        }
    }

    fn validateLoad(
        *_,
        module: *const Module,
        resolved: *const HandleVec(Expression, TypeResolution),
        type_flags: *const HandleVec(Type, TypeFlags),
        pointer: Handle(Expression),
    ): ExprValidationErr!void {
        const ptr_res = try _.resolveExpr(resolved, pointer);
        const ptr_inner = ptr_res.innerWith(&module.types);
        let ok_ptr = false;
        switch (ptr_inner) {
            .Pointer { base, space } => {
                if (space.access().contains(StorageAccess.LOAD)) {
                    if (tf := type_flags.get(base)) {
                        ok_ptr = tf.contains(TypeFlags.SIZED);
                    } else {
                        ok_ptr = true;
                    }
                }
            },
            .ValuePointer { space } => {
                ok_ptr = space.access().contains(StorageAccess.LOAD);
            },
            else => {},
        }
        if (!ok_ptr) {
            _.last_error = .InvalidPointerType(pointer);
            return error.InvalidExpression;
        }
    }

    fn validateImageSample(
        *_,
        module: *const Module,
        resolved: *const HandleVec(Expression, TypeResolution),
        image: Handle(Expression),
        sampler: Handle(Expression),
        gather: SwizzleComponent?,
        coordinate: Handle(Expression),
        array_index: Handle(Expression)?,
        offset: Handle(Expression)?,
        level: SampleLevel,
        depth_ref: Handle(Expression)?,
    ): ExprValidationErr!ShaderStages {
        const img_res = try _.resolveExpr(resolved, image);
        const samp_res = try _.resolveExpr(resolved, sampler);
        const coord_res = try _.resolveExpr(resolved, coordinate);

        // Check sampler
        let is_comparison_sampler = false;
        let sampler_ok = false;
        switch (samp_res.innerWith(&module.types)) {
            .Sampler { comparison } => {
                sampler_ok = true;
                is_comparison_sampler = comparison;
            },
            else => {},
        }
        if (!sampler_ok) {
            _.last_error = .InvalidSamplerType(sampler);
            return error.InvalidExpression;
        }
        if ((depth_ref != null) != is_comparison_sampler) {
            _.last_error = .InvalidSamplerType(sampler);
            return error.InvalidExpression;
        }

        // Check image type
        let img_dim: ImageDimension = .D2;
        let img_arrayed = false;
        let img_ok = false;
        switch (img_res.innerWith(&module.types)) {
            .Image { dim, arrayed, class: img_class } => {
                img_dim = dim;
                img_arrayed = arrayed;
                switch (img_class) {
                    .Sampled { multi } => img_ok = !multi,
                    .Depth { multi } => img_ok = !multi,
                    .External => img_ok = true,
                    .Storage => img_ok = false,
                }
            },
            else => {},
        }
        if (!img_ok) {
            _.last_error = .InvalidImageClass(image);
            return error.InvalidExpression;
        }

        // Check coordinate dimension & float scalar
        const expected_coord_len = img_dim.requiredCoordinateSize();
        const coord_inner = coord_res.innerWith(&module.types);
        const coord_ok = matchesFloatVectorOrScalar(coord_inner, expected_coord_len);
        if (!coord_ok) {
            _.last_error = .InvalidImageCoordinateType(coordinate);
            return error.InvalidExpression;
        }

        // Check array_index presence & integer type
        if (ai := array_index) {
            if (!img_arrayed) {
                _.last_error = .InvalidImageArrayIndexType(ai);
                return error.InvalidExpression;
            }
            const ai_res = try _.resolveExpr(resolved, ai);
            if (!isIntScalar(ai_res.innerWith(&module.types))) {
                _.last_error = .InvalidImageArrayIndexType(ai);
                return error.InvalidExpression;
            }
        } else if (img_arrayed) {
            _.last_error = .InvalidImageClass(image);
            return error.InvalidExpression;
        }

        // Check gather dimension (only 2D or Cube)
        if (gather != null) {
            if (img_dim != .D2 && img_dim != .Cube) {
                _.last_error = .InvalidGatherDimension;
                return error.InvalidExpression;
            }
        }

        // Check offset
        if (off := offset) {
            const off_res = try _.resolveExpr(resolved, off);
            const off_inner = off_res.innerWith(&module.types);
            if (!matchesIntVectorOrScalar(off_inner, expected_coord_len)) {
                _.last_error = .InvalidImageOffsetType(off);
                return error.InvalidExpression;
            }
        }

        // Check depth_ref
        if (dr := depth_ref) {
            const dr_res = try _.resolveExpr(resolved, dr);
            if (!isFloatScalar(dr_res.innerWith(&module.types))) {
                _.last_error = .InvalidImageDepthRefType(dr);
                return error.InvalidExpression;
            }
        }

        // Check sample level & stage restriction
        let stages = ShaderStages.ALL;
        switch (level) {
            .Auto => {
                stages = ShaderStages.FRAGMENT;
            },
            .Bias(bias_h) => {
                const b_res = try _.resolveExpr(resolved, bias_h);
                if (!isFloatScalar(b_res.innerWith(&module.types))) {
                    _.last_error = .InvalidImageLevelType(bias_h);
                    return error.InvalidExpression;
                }
                stages = ShaderStages.FRAGMENT;
            },
            .Exact(lvl_h) => {
                const l_res = try _.resolveExpr(resolved, lvl_h);
                if (!isFloatScalar(l_res.innerWith(&module.types))) {
                    _.last_error = .InvalidImageLevelType(lvl_h);
                    return error.InvalidExpression;
                }
            },
            .Gradient { x, y } => {
                const x_res = try _.resolveExpr(resolved, x);
                const y_res = try _.resolveExpr(resolved, y);
                if (!matchesFloatVectorOrScalar(x_res.innerWith(&module.types), expected_coord_len)) {
                    _.last_error = .InvalidImageLevelType(x);
                    return error.InvalidExpression;
                }
                if (!matchesFloatVectorOrScalar(y_res.innerWith(&module.types), expected_coord_len)) {
                    _.last_error = .InvalidImageLevelType(y);
                    return error.InvalidExpression;
                }
            },
            .Zero => {},
        }

        return stages;
    }

    fn validateImageLoad(
        *_,
        module: *const Module,
        resolved: *const HandleVec(Expression, TypeResolution),
        image: Handle(Expression),
        coordinate: Handle(Expression),
        array_index: Handle(Expression)?,
        sample: Handle(Expression)?,
        level: Handle(Expression)?,
    ): ExprValidationErr!void {
        const img_res = try _.resolveExpr(resolved, image);
        const coord_res = try _.resolveExpr(resolved, coordinate);

        let img_dim: ImageDimension = .D2;
        let img_arrayed = false;
        let is_multi = false;
        let img_ok = false;
        switch (img_res.innerWith(&module.types)) {
            .Image { dim, arrayed, class: img_class } => {
                img_dim = dim;
                img_arrayed = arrayed;
                switch (img_class) {
                    .Sampled { multi } => {
                        img_ok = true;
                        is_multi = multi;
                    },
                    .Depth { multi } => {
                        img_ok = true;
                        is_multi = multi;
                    },
                    .Storage { access } => {
                        img_ok = access.contains(StorageAccess.LOAD);
                    },
                    .External => {
                        img_ok = true;
                    },
                }
            },
            else => {},
        }
        if (!img_ok) {
            _.last_error = .InvalidImageClass(image);
            return error.InvalidExpression;
        }

        const expected_coord_len = img_dim.requiredCoordinateSize();
        if (!matchesIntVectorOrScalar(coord_res.innerWith(&module.types), expected_coord_len)) {
            _.last_error = .InvalidImageCoordinateType(coordinate);
            return error.InvalidExpression;
        }
        if (ai := array_index) {
            if (!img_arrayed) {
                _.last_error = .InvalidImageArrayIndexType(ai);
                return error.InvalidExpression;
            }
            const ai_res = try _.resolveExpr(resolved, ai);
            if (!isIntScalar(ai_res.innerWith(&module.types))) {
                _.last_error = .InvalidImageArrayIndexType(ai);
                return error.InvalidExpression;
            }
        }
        if (sp := sample) {
            if (!is_multi) {
                _.last_error = .InvalidImageSampleType(sp);
                return error.InvalidExpression;
            }
            const sp_res = try _.resolveExpr(resolved, sp);
            if (!isIntScalar(sp_res.innerWith(&module.types))) {
                _.last_error = .InvalidImageSampleType(sp);
                return error.InvalidExpression;
            }
        }
        if (lv := level) {
            if (is_multi) {
                _.last_error = .InvalidImageLevelType(lv);
                return error.InvalidExpression;
            }
            const lv_res = try _.resolveExpr(resolved, lv);
            if (!isIntScalar(lv_res.innerWith(&module.types))) {
                _.last_error = .InvalidImageLevelType(lv);
                return error.InvalidExpression;
            }
        }
    }

    fn validateImageQuery(
        *_,
        module: *const Module,
        resolved: *const HandleVec(Expression, TypeResolution),
        image: Handle(Expression),
        query: ImageQuery,
    ): ExprValidationErr!void {
        const img_res = try _.resolveExpr(resolved, image);
        let is_img = false;
        let is_arrayed = false;
        let is_multi = false;
        switch (img_res.innerWith(&module.types)) {
            .Image { arrayed, class: img_class } => {
                is_img = true;
                is_arrayed = arrayed;
                switch (img_class) {
                    .Sampled { multi } => is_multi = multi,
                    .Depth { multi } => is_multi = multi,
                    else => {},
                }
            },
            else => {},
        }
        if (!is_img) {
            _.last_error = .InvalidImageQuery(image);
            return error.InvalidExpression;
        }
        switch (query) {
            .Size { level } => {
                if (lv := level) {
                    const lv_res = try _.resolveExpr(resolved, lv);
                    if (!isIntScalar(lv_res.innerWith(&module.types))) {
                        _.last_error = .InvalidImageLevelType(lv);
                        return error.InvalidExpression;
                    }
                }
            },
            .NumLayers => {
                if (!is_arrayed) {
                    _.last_error = .InvalidImageQuery(image);
                    return error.InvalidExpression;
                }
            },
            .NumSamples => {
                if (!is_multi) {
                    _.last_error = .InvalidImageQuery(image);
                    return error.InvalidExpression;
                }
            },
            .NumLevels => {
                if (is_multi) {
                    _.last_error = .InvalidImageQuery(image);
                    return error.InvalidExpression;
                }
            },
        }
    }

    fn validateUnary(
        *_,
        module: *const Module,
        resolved: *const HandleVec(Expression, TypeResolution),
        op: UnaryOperator,
        sub: Handle(Expression),
    ): ExprValidationErr!void {
        const sub_res = try _.resolveExpr(resolved, sub);
        const sc_opt = sub_res.innerWith(&module.types).scalar();
        if (sc_opt == null) {
            _.last_error = .InvalidUnaryOperandType { op: op, expr: sub };
            return error.InvalidExpression;
        }
        const sc = sc_opt.?;
        const ok = switch (op) {
            .Negate => sc.kind == .Sint || sc.kind == .Float,
            .LogicalNot => sc.kind == .Bool,
            .BitwiseNot => sc.kind == .Sint || sc.kind == .Uint,
        };
        if (!ok) {
            _.last_error = .InvalidUnaryOperandType { op: op, expr: sub };
            return error.InvalidExpression;
        }
    }

    fn validateBinary(
        *_,
        module: *const Module,
        resolved: *const HandleVec(Expression, TypeResolution),
        op: BinaryOperator,
        left: Handle(Expression),
        right: Handle(Expression),
    ): ExprValidationErr!void {
        const l_res = try _.resolveExpr(resolved, left);
        const r_res = try _.resolveExpr(resolved, right);
        const l_inner = l_res.innerWith(&module.types);
        const r_inner = r_res.innerWith(&module.types);
        const l_sc_opt = l_inner.scalar();
        if (l_sc_opt == null) {
            _.last_error = .InvalidBinaryOperandTypes { op: op, left: left, right: right };
            return error.InvalidExpression;
        }
        const l_sc = l_sc_opt.?;
        const r_sc_opt = r_inner.scalar();
        if (r_sc_opt == null) {
            _.last_error = .InvalidBinaryOperandTypes { op: op, left: left, right: right };
            return error.InvalidExpression;
        }
        const r_sc = r_sc_opt.?;

        const ok = switch (op) {
            .Add | .Subtract | .Divide | .Modulo => l_sc.eql(r_sc) && l_sc.isNumeric(),
            .Multiply => l_sc.eql(r_sc) && l_sc.isNumeric(),
            .Equal | .NotEqual => l_sc.eql(r_sc),
            .Less | .LessEqual | .Greater | .GreaterEqual => l_sc.eql(r_sc) && l_sc.isNumeric(),
            .And | .ExclusiveOr | .InclusiveOr => l_sc.eql(r_sc) && (l_sc.isInt() || l_sc.kind == .Bool),
            .LogicalAnd | .LogicalOr => l_sc.kind == .Bool && r_sc.kind == .Bool,
            .ShiftLeft | .ShiftRight => l_sc.isInt() && r_sc.kind == .Uint,
        };
        if (!ok) {
            _.last_error = .InvalidBinaryOperandTypes { op: op, left: left, right: right };
            return error.InvalidExpression;
        }
    }

    fn validateSelect(
        *_,
        module: *const Module,
        resolved: *const HandleVec(Expression, TypeResolution),
        condition: Handle(Expression),
        accept: Handle(Expression),
        reject: Handle(Expression),
    ): ExprValidationErr!void {
        const c_res = try _.resolveExpr(resolved, condition);
        const a_res = try _.resolveExpr(resolved, accept);
        const r_res = try _.resolveExpr(resolved, reject);
        const c_inner = c_res.innerWith(&module.types);
        const a_inner = a_res.innerWith(&module.types);
        const r_inner = r_res.innerWith(&module.types);
        if (c_inner.scalarKind() != .Bool) {
            _.last_error = .InvalidSelectTypes;
            return error.InvalidExpression;
        }
        if (!compareTypes(a_inner, r_inner, &module.types)) {
            _.last_error = .InvalidSelectTypes;
            return error.InvalidExpression;
        }
    }

    fn validateRelational(
        *_,
        module: *const Module,
        resolved: *const HandleVec(Expression, TypeResolution),
        fun: RelationalFunction,
        argument: Handle(Expression),
    ): ExprValidationErr!void {
        const a_res = try _.resolveExpr(resolved, argument);
        const a_inner = a_res.innerWith(&module.types);
        const ok = switch (fun) {
            .All | .Any => a_inner == .Vector && a_inner.scalarKind() == .Bool,
            .IsNan | .IsInf => (a_inner == .Scalar || a_inner == .Vector) && a_inner.scalarKind() == .Float,
        };
        if (!ok) {
            _.last_error = .InvalidRelationalArgument(argument);
            return error.InvalidExpression;
        }
    }

    fn validateMath(
        *_,
        module: *const Module,
        resolved: *const HandleVec(Expression, TypeResolution),
        fun: MathFunction,
        arg: Handle(Expression),
        arg1: Handle(Expression)?,
        arg2: Handle(Expression)?,
        arg3: Handle(Expression)?,
    ): ExprValidationErr!void {
        const expected = fun.argumentCount();
        let actual: usize = 1;
        if (arg1 != null) actual += 1;
        if (arg2 != null) actual += 1;
        if (arg3 != null) actual += 1;
        if (actual != expected) {
            _.last_error = .InvalidMathArgumentCount { fun: fun, expected: expected, actual: actual };
            return error.InvalidExpression;
        }
        const a0_res = try _.resolveExpr(resolved, arg);
        if (a0_res.innerWith(&module.types).scalar() == null) {
            _.last_error = .InvalidMathArgumentType { fun: fun, arg: arg };
            return error.InvalidExpression;
        }
    }

    fn validateAs(
        *_,
        module: *const Module,
        resolved: *const HandleVec(Expression, TypeResolution),
        sub: Handle(Expression),
        target: Scalar,
    ): ExprValidationErr!void {
        const sub_res = try _.resolveExpr(resolved, sub);
        const sub_inner = sub_res.innerWith(&module.types);
        if (sub_inner.scalar() == null) {
            _.last_error = .InvalidCastArgument(sub);
            return error.InvalidExpression;
        }
        if (target.kind == .Float && target.width == 8 && !_.capabilities.contains(Capabilities.FLOAT64)) {
            _.last_error = .MissingCapability(Capabilities.FLOAT64);
            return error.MissingCapability;
        }
        if (target.kind == .Float && target.width == 2 && !_.capabilities.contains(Capabilities.SHADER_FLOAT16)) {
            _.last_error = .MissingCapability(Capabilities.SHADER_FLOAT16);
            return error.MissingCapability;
        }
    }

    fn validateBitcast(
        *_,
        module: *const Module,
        resolved: *const HandleVec(Expression, TypeResolution),
        sub: Handle(Expression),
        ty: Handle(Type),
    ): ExprValidationErr!void {
        if (ty.index() >= module.types.len()) {
            _.last_error = .DoesntExist;
            return error.InvalidExpression;
        }
        const sub_res = try _.resolveExpr(resolved, sub);
        const src_bits = scalarOrVecBitWidth(sub_res.innerWith(&module.types));
        const dst_bits = scalarOrVecBitWidth(module.types.get(ty).inner);
        if (src_bits == 0 || dst_bits == 0) {
            _.last_error = .InvalidBitcastType(sub);
            return error.InvalidExpression;
        }
        if (src_bits != dst_bits) {
            _.last_error = .InvalidBitcastSizeMismatch(sub);
            return error.InvalidExpression;
        }
    }

    fn validateArrayLength(
        *_,
        module: *const Module,
        resolved: *const HandleVec(Expression, TypeResolution),
        ptr: Handle(Expression),
    ): ExprValidationErr!void {
        const ptr_res = try _.resolveExpr(resolved, ptr);
        let ok = false;
        switch (ptr_res.innerWith(&module.types)) {
            .Pointer { base } => {
                if (base.index() < module.types.len()) {
                    switch (module.types.get(base).inner) {
                        .Array { size } => ok = (size == .Dynamic),
                        else => {},
                    }
                }
            },
            else => {},
        }
        if (!ok) {
            _.last_error = .InvalidArrayType(ptr);
            return error.InvalidExpression;
        }
    }

    fn validateRayQueryHandle(
        *_,
        module: *const Module,
        resolved: *const HandleVec(Expression, TypeResolution),
        query: Handle(Expression),
    ): ExprValidationErr!void {
        const q_res = try _.resolveExpr(resolved, query);
        let ok = false;
        switch (q_res.innerWith(&module.types)) {
            .Pointer { base } => {
                if (base.index() < module.types.len()) {
                    ok = (module.types.get(base).inner == .RayQuery);
                }
            },
            else => {},
        }
        if (!ok) {
            _.last_error = .InvalidRayQueryType(query);
            return error.InvalidExpression;
        }
    }
}

// ============================================================================
// Part 2: Function, Block & Statement Validation (`valid/function.rs`)
// ============================================================================

/// Error returned when validating a `Statement::Call`.
/// Mirrors `naga::valid::function::CallError`.
pub enum CallError {
    ArgumentCountMismatch: {
        required: usize,
        seen: usize,
    },
    ArgumentTypeMismatch: {
        index: usize,
    },
    ResultAlreadyInScope: Handle(Expression),
    ResultTypeMismatch: Handle(Expression),
    ExpressionMismatch: Handle(Expression)?,
    ArgumentPointerAliasing: usize,
}

/// Error returned when validating a `Statement::Atomic` or `Statement::ImageAtomic`.
/// Mirrors `naga::valid::function::AtomicError`.
pub enum AtomicError {
    InvalidPointer: Handle(Expression),
    InvalidOperand: Handle(Expression),
    InvalidResult: Handle(Expression),
    InvalidResultType: Handle(Expression),
    MissingCapability: Capabilities,
}

/// Error returned when validating subgroup statements.
/// Mirrors `naga::valid::function::SubgroupError`.
pub enum SubgroupError {
    UnsupportedOperation: SubgroupOperation,
    InvalidOperand: Handle(Expression),
    InvalidResult: Handle(Expression),
    MissingCapability: Capabilities,
}

/// Error returned when validating a `LocalVariable`.
/// Mirrors `naga::valid::function::LocalVariableError`.
pub enum LocalVariableError {
    InvalidType: Handle(Type),
    InitializerTypeMismatch: Handle(Expression),
}

/// Comprehensive function validation error.
/// Mirrors `naga::valid::function::FunctionError`.
pub enum FuncValidationError {
    Expression: {
        handle: Handle(Expression),
        err: ExprValidationError,
    },
    ExpressionAlreadyInScope: Handle(Expression),
    LocalVariable: {
        handle: Handle(LocalVariable),
        err: LocalVariableError,
    },
    InvalidArgumentType: {
        index: usize,
        ty: Handle(Type),
    },
    InvalidReturnType: Handle(Type),
    InvalidIfType: Handle(Expression),
    InvalidSwitchType: Handle(Expression),
    ConflictingSwitchCase,
    MissingDefaultSwitchCase,
    LastCaseFallTrough,
    InvalidStorePointer: Handle(Expression),
    InvalidStoreValue: Handle(Expression),
    InvalidStoreTypes: {
        pointer: Handle(Expression),
        value: Handle(Expression),
    },
    InvalidImageStore: Handle(Expression),
    InvalidCall: {
        function: Handle(Function),
        err: CallError,
    },
    InvalidAtomic: AtomicError,
    InvalidSubgroup: SubgroupError,
    InvalidWorkGroupUniformLoad: Handle(Expression),
    InvalidReturnValue: Handle(Expression)?,
    MissingReturn,
    BreakOutsideLoopOrSwitch,
    ContinueOutsideLoop,
    ReturnInContinuing,
    KillInContinuing,
    InvalidEmitPreEmitted: Handle(Expression),
    MissingCapability: Capabilities,
}

pub err FuncValidationErr {
    InvalidFunction,
    MissingCapability,
    OutOfMemory,
}

/// Control-flow abilities active in the current `BlockContext`.
pub struct BlockAbilities {
    bits: u8 = 0,

    pub const EMPTY: BlockAbilities = BlockAbilities{ bits: 0 };
    pub const CAN_BREAK: BlockAbilities = BlockAbilities{ bits: 1 << 0 };
    pub const CAN_CONTINUE: BlockAbilities = BlockAbilities{ bits: 1 << 1 };
    pub const CAN_RETURN: BlockAbilities = BlockAbilities{ bits: 1 << 2 };
    pub const CAN_KILL: BlockAbilities = BlockAbilities{ bits: 1 << 3 };
    pub const FUNCTION_ROOT: BlockAbilities = BlockAbilities{ bits: (1 << 2) | (1 << 3) };

    fn contains(flag: BlockAbilities): bool {
        return (_.bits & flag.bits) == flag.bits;
    }

    fn with(flag: BlockAbilities): BlockAbilities {
        return BlockAbilities{ bits: _.bits | flag.bits };
    }

    fn without(flag: BlockAbilities): BlockAbilities {
        return BlockAbilities{ bits: _.bits & ~flag.bits };
    }
}

/// Summary returned by `FunctionValidator.validateBlock`.
/// Mirrors `naga::valid::function::BlockInfo`.
pub struct BlockInfo {
    stages: ShaderStages = ShaderStages.ALL,
    finished: bool = false,
}

/// Full function & statement validator.
/// Mirrors `Validator::validate_function` and `Validator::validate_block` in `valid/function.rs`.
pub struct FunctionValidator {
    flags: ValidationFlags,
    capabilities: Capabilities,
    expr_validator: ExpressionValidator,
    last_error: FuncValidationError? = null,

    static fn init(flags: ValidationFlags, capabilities: Capabilities): FunctionValidator {
        return FunctionValidator{
            flags: flags,
            capabilities: capabilities,
            expr_validator: ExpressionValidator.init(capabilities),
            last_error: null,
        };
    }

    /// Validates `func` (arguments, result, local variables, expressions, and body block).
    fn validateFunction(
        *_,
        allocator: std.mem.Allocator,
        module: *const Module,
        func: *const Function,
        resolved: *const HandleVec(Expression, TypeResolution),
        type_flags: *const HandleVec(Type, TypeFlags),
        callee_infos: *const HandleVec(Function, FunctionInfo),
    ): FuncValidationErr!BlockInfo {
        _.last_error = null;

        // 1. Validate arguments
        let ai: usize = 0;
        while (ai < func.arguments.items.len) {
            const arg = func.arguments.items[ai];
            if (arg.ty.index() >= module.types.len()) {
                _.last_error = .InvalidArgumentType { index: ai, ty: arg.ty };
                return error.InvalidFunction;
            }
            if (tf := type_flags.get(arg.ty)) {
                if (!tf.contains(TypeFlags.ARGUMENT)) {
                    _.last_error = .InvalidArgumentType { index: ai, ty: arg.ty };
                    return error.InvalidFunction;
                }
            }
            ai += 1;
        }

        // 2. Validate result type
        let ret_ty: Handle(Type)? = null;
        if (res := func.result) {
            if (res.ty.index() >= module.types.len()) {
                _.last_error = .InvalidReturnType(res.ty);
                return error.InvalidFunction;
            }
            if (tf := type_flags.get(res.ty)) {
                if (!tf.contains(TypeFlags.CONSTRUCTIBLE)) {
                    _.last_error = .InvalidReturnType(res.ty);
                    return error.InvalidFunction;
                }
            }
            ret_ty = res.ty;
        }

        // 3. Validate local variables
        let li: usize = 0;
        while (li < func.local_variables.len()) {
            const lh = Handle(LocalVariable).fromUsize(li);
            const lv = func.local_variables.get(lh);
            if (lv.ty.index() >= module.types.len()) {
                _.last_error = .LocalVariable { handle: lh, err: .InvalidType(lv.ty) };
                return error.InvalidFunction;
            }
            if (tf := type_flags.get(lv.ty)) {
                if (!tf.contains(TypeFlags.CONSTRUCTIBLE)) {
                    _.last_error = .LocalVariable { handle: lh, err: .InvalidType(lv.ty) };
                    return error.InvalidFunction;
                }
            }
            if (init_h := lv.init) {
                if (init_res := resolved.get(init_h)) {
                    const expected_inner = module.types.get(lv.ty).inner;
                    if (!compareTypes(init_res.innerWith(&module.types), expected_inner, &module.types)) {
                        _.last_error = .LocalVariable { handle: lh, err: .InitializerTypeMismatch(init_h) };
                        return error.InvalidFunction;
                    }
                } else {
                    _.last_error = .LocalVariable { handle: lh, err: .InitializerTypeMismatch(init_h) };
                    return error.InvalidFunction;
                }
            }
            li += 1;
        }

        // 4. Validate all expressions in the function arena
        let expr_stages = ShaderStages.ALL;
        let ei: usize = 0;
        while (ei < func.expressions.len()) {
            const eh = Handle(Expression).fromUsize(ei);
            const st = _.expr_validator.validateExpression(
                allocator,
                module,
                func,
                eh,
                resolved,
                type_flags,
            ) catch {
                if (ee := _.expr_validator.last_error) {
                    _.last_error = .Expression { handle: eh, err: ee };
                }
                return error.InvalidFunction;
            };
            expr_stages = expr_stages.intersection(st);
            ei += 1;
        }

        // 5. Track emitted/in-scope expressions and validate body block
        let in_scope = HandleSet(Expression).forArena(allocator, &func.expressions) catch return error.OutOfMemory;
        defer in_scope.deinit(allocator);
        // Pre-emitted expressions are immediately in scope
        let pe_i: usize = 0;
        while (pe_i < func.expressions.len()) {
            const eh = Handle(Expression).fromUsize(pe_i);
            if (expressionNeedsPreEmit(func.expressions.get(eh))) {
                * = in_scope.insert(eh);
            }
            pe_i += 1;
        }

        let info = try _.validateBlock(
            allocator,
            module,
            func,
            &func.body,
            resolved,
            type_flags,
            callee_infos,
            &in_scope,
            BlockAbilities.FUNCTION_ROOT,
            ret_ty,
        );
        info.stages = info.stages.intersection(expr_stages);

        // 6. Functions with a return type must terminate on all paths
        if (ret_ty != null && !info.finished) {
            _.last_error = .MissingReturn;
            return error.InvalidFunction;
        }

        return info;
    }

    fn validateBlock(
        *_,
        allocator: std.mem.Allocator,
        module: *const Module,
        func: *const Function,
        block: *const Block,
        resolved: *const HandleVec(Expression, TypeResolution),
        type_flags: *const HandleVec(Type, TypeFlags),
        callee_infos: *const HandleVec(Function, FunctionInfo),
        in_scope: *HandleSet(Expression),
        abilities: BlockAbilities,
        return_type: Handle(Type)?,
    ): FuncValidationErr!BlockInfo {
        let stages = ShaderStages.ALL;
        let finished = false;

        for (stmt of block.slice()) {
            switch (stmt) {
                .Emit(range) => {
                    let it = range.iter();
                    while (h := it.next()) {
                        if (h.index() >= func.expressions.len()) {
                            _.last_error = .Expression { handle: h, err: .DoesntExist };
                            return error.InvalidFunction;
                        }
                        if (expressionNeedsPreEmit(func.expressions.get(h))) {
                            _.last_error = .InvalidEmitPreEmitted(h);
                            return error.InvalidFunction;
                        }
                        if (!in_scope.insert(h)) {
                            _.last_error = .ExpressionAlreadyInScope(h);
                            return error.InvalidFunction;
                        }
                    }
                },
                .Block(sub) => {
                    const sub_info = try _.validateBlock(
                        allocator,
                        module,
                        func,
                        &sub,
                        resolved,
                        type_flags,
                        callee_infos,
                        in_scope,
                        abilities,
                        return_type,
                    );
                    stages = stages.intersection(sub_info.stages);
                    if (sub_info.finished) finished = true;
                },
                .If { condition, accept, reject } => {
                    const cond_res_opt = resolved.get(condition);
                    if (cond_res_opt == null) {
                        _.last_error = .InvalidIfType(condition);
                        return error.InvalidFunction;
                    }
                    const cond_res = cond_res_opt.?;
                    if (!isBoolScalar(cond_res.innerWith(&module.types))) {
                        _.last_error = .InvalidIfType(condition);
                        return error.InvalidFunction;
                    }
                    const a_info = try _.validateBlock(
                        allocator,
                        module,
                        func,
                        &accept,
                        resolved,
                        type_flags,
                        callee_infos,
                        in_scope,
                        abilities,
                        return_type,
                    );
                    const r_info = try _.validateBlock(
                        allocator,
                        module,
                        func,
                        &reject,
                        resolved,
                        type_flags,
                        callee_infos,
                        in_scope,
                        abilities,
                        return_type,
                    );
                    stages = stages.intersection(a_info.stages).intersection(r_info.stages);
                    if (a_info.finished && r_info.finished) finished = true;
                },
                .Switch { selector, cases } => {
                    const sel_res_opt = resolved.get(selector);
                    if (sel_res_opt == null) {
                        _.last_error = .InvalidSwitchType(selector);
                        return error.InvalidFunction;
                    }
                    const sel_res = sel_res_opt.?;
                    if (!isIntScalar(sel_res.innerWith(&module.types))) {
                        _.last_error = .InvalidSwitchType(selector);
                        return error.InvalidFunction;
                    }
                    let has_default = false;
                    let all_finished = cases.items.len > 0;
                    const sw_abilities = abilities.with(BlockAbilities.CAN_BREAK);
                    let ci: usize = 0;
                    while (ci < cases.items.len) {
                        const c = cases.items[ci];
                        if (c.value == .Default) {
                            if (has_default) {
                                _.last_error = .ConflictingSwitchCase;
                                return error.InvalidFunction;
                            }
                            has_default = true;
                        }
                        if (c.fall_through && ci + 1 == cases.items.len) {
                            _.last_error = .LastCaseFallTrough;
                            return error.InvalidFunction;
                        }
                        const c_info = try _.validateBlock(
                            allocator,
                            module,
                            func,
                            &c.body,
                            resolved,
                            type_flags,
                            callee_infos,
                            in_scope,
                            sw_abilities,
                            return_type,
                        );
                        stages = stages.intersection(c_info.stages);
                        if (!c_info.finished && !c.fall_through) {
                            all_finished = false;
                        }
                        ci += 1;
                    }
                    if (!has_default) {
                        _.last_error = .MissingDefaultSwitchCase;
                        return error.InvalidFunction;
                    }
                    if (all_finished) finished = true;
                },
                .Loop { body, continuing, break_if } => {
                    const body_abilities = abilities.with(BlockAbilities.CAN_BREAK).with(BlockAbilities.CAN_CONTINUE);
                    const b_info = try _.validateBlock(
                        allocator,
                        module,
                        func,
                        &body,
                        resolved,
                        type_flags,
                        callee_infos,
                        in_scope,
                        body_abilities,
                        return_type,
                    );
                    const cont_abilities = BlockAbilities.EMPTY;
                    const c_info = try _.validateBlock(
                        allocator,
                        module,
                        func,
                        &continuing,
                        resolved,
                        type_flags,
                        callee_infos,
                        in_scope,
                        cont_abilities,
                        return_type,
                    );
                    if (bif := break_if) {
                        const bif_res_opt = resolved.get(bif);
                        if (bif_res_opt == null) {
                            _.last_error = .InvalidIfType(bif);
                            return error.InvalidFunction;
                        }
                        const bif_res = bif_res_opt.?;
                        if (!isBoolScalar(bif_res.innerWith(&module.types))) {
                            _.last_error = .InvalidIfType(bif);
                            return error.InvalidFunction;
                        }
                    }
                    stages = stages.intersection(b_info.stages).intersection(c_info.stages);
                },
                .Break => {
                    if (!abilities.contains(BlockAbilities.CAN_BREAK)) {
                        _.last_error = .BreakOutsideLoopOrSwitch;
                        return error.InvalidFunction;
                    }
                    finished = true;
                },
                .Continue => {
                    if (!abilities.contains(BlockAbilities.CAN_CONTINUE)) {
                        _.last_error = .ContinueOutsideLoop;
                        return error.InvalidFunction;
                    }
                    finished = true;
                },
                .Return { value } => {
                    if (!abilities.contains(BlockAbilities.CAN_RETURN)) {
                        _.last_error = .ReturnInContinuing;
                        return error.InvalidFunction;
                    }
                    if (val_h := value) {
                        if (rt := return_type) {
                            const val_res_opt = resolved.get(val_h);
                            if (val_res_opt == null) {
                                _.last_error = .InvalidReturnValue(val_h);
                                return error.InvalidFunction;
                            }
                            const val_res = val_res_opt.?;
                            if (!compareTypes(val_res.innerWith(&module.types), module.types.get(rt).inner, &module.types)) {
                                _.last_error = .InvalidReturnValue(val_h);
                                return error.InvalidFunction;
                            }
                        } else {
                            _.last_error = .InvalidReturnValue(val_h);
                            return error.InvalidFunction;
                        }
                    } else if (return_type != null) {
                        _.last_error = .InvalidReturnValue(null);
                        return error.InvalidFunction;
                    }
                    finished = true;
                },
                .Kill => {
                    if (!abilities.contains(BlockAbilities.CAN_KILL)) {
                        _.last_error = .KillInContinuing;
                        return error.InvalidFunction;
                    }
                    stages = stages.intersection(ShaderStages.FRAGMENT);
                    finished = true;
                },
                .ControlBarrier(barrier) => {
                    stages = stages.intersection(try _.validateBarrierStmt(barrier));
                },
                .MemoryBarrier(barrier) => {
                    stages = stages.intersection(try _.validateBarrierStmt(barrier));
                },
                .Store { pointer, value } => {
                    try _.validateStoreStmt(module, resolved, type_flags, pointer, value);
                },
                .ImageStore { image, coordinate, value } => {
                    try _.validateImageStoreStmt(module, resolved, image, coordinate, value);
                },
                .Atomic { pointer, fun, value, result } => {
                    try _.validateAtomicStmt(module, resolved, in_scope, pointer, fun, value, result);
                },
                .ImageAtomic { image, value } => {
                    try _.validateImageAtomicStmt(module, resolved, image, value);
                },
                .WorkGroupUniformLoad { pointer, result } => {
                    try _.validateWorkGroupUniformLoadStmt(module, resolved, in_scope, pointer, result);
                    stages = stages.intersection(ShaderStages.COMPUTE_LIKE);
                },
                .Call { function: callee_h, arguments, result } => {
                    const c_stages = try _.validateCallStmt(
                        module,
                        resolved,
                        callee_infos,
                        in_scope,
                        callee_h,
                        arguments.items,
                        result,
                    );
                    stages = stages.intersection(c_stages);
                },
                .SubgroupBallot { result } => {
                    if (!_.capabilities.contains(Capabilities.SUBGROUP)) {
                        _.last_error = .InvalidSubgroup(.MissingCapability(Capabilities.SUBGROUP));
                        return error.MissingCapability;
                    }
                    if (!in_scope.insert(result)) {
                        _.last_error = .ExpressionAlreadyInScope(result);
                        return error.InvalidFunction;
                    }
                },
                .SubgroupCollectiveOperation { result } => {
                    if (!_.capabilities.contains(Capabilities.SUBGROUP)) {
                        _.last_error = .InvalidSubgroup(.MissingCapability(Capabilities.SUBGROUP));
                        return error.MissingCapability;
                    }
                    if (!in_scope.insert(result)) {
                        _.last_error = .ExpressionAlreadyInScope(result);
                        return error.InvalidFunction;
                    }
                },
                .SubgroupGather { result } => {
                    if (!_.capabilities.contains(Capabilities.SUBGROUP)) {
                        _.last_error = .InvalidSubgroup(.MissingCapability(Capabilities.SUBGROUP));
                        return error.MissingCapability;
                    }
                    if (!in_scope.insert(result)) {
                        _.last_error = .ExpressionAlreadyInScope(result);
                        return error.InvalidFunction;
                    }
                },
                .SubgroupBallotFindBit { result } => {
                    if (!_.capabilities.contains(Capabilities.SUBGROUP)) {
                        _.last_error = .InvalidSubgroup(.MissingCapability(Capabilities.SUBGROUP));
                        return error.MissingCapability;
                    }
                    if (!in_scope.insert(result)) {
                        _.last_error = .ExpressionAlreadyInScope(result);
                        return error.InvalidFunction;
                    }
                },
                .RayQuery { fun } => {
                    if (!_.capabilities.contains(Capabilities.RAY_QUERY)) {
                        _.last_error = .MissingCapability(Capabilities.RAY_QUERY);
                        return error.MissingCapability;
                    }
                    switch (fun) {
                        .Proceed { result } => {
                            if (!in_scope.insert(result)) {
                                _.last_error = .ExpressionAlreadyInScope(result);
                                return error.InvalidFunction;
                            }
                        },
                        else => {},
                    }
                },
                .HitObject | .RayPipelineFunction | .CooperativeStore | .DebugPrintf => {},
            }
        }

        return BlockInfo{ stages: stages, finished: finished };
    }

    fn validateBarrierStmt(*_, barrier: Barrier): FuncValidationErr!ShaderStages {
        if (barrier.contains(Barrier.SUB_GROUP)) {
            if (!_.capabilities.contains(Capabilities.SUBGROUP_BARRIER)) {
                _.last_error = .MissingCapability(Capabilities.SUBGROUP_BARRIER);
                return error.MissingCapability;
            }
            return ShaderStages.ALL;
        }
        return ShaderStages.COMPUTE_LIKE;
    }

    fn validateStoreStmt(
        *_,
        module: *const Module,
        resolved: *const HandleVec(Expression, TypeResolution),
        type_flags: *const HandleVec(Type, TypeFlags),
        pointer: Handle(Expression),
        value: Handle(Expression),
    ): FuncValidationErr!void {
        const ptr_res_opt = resolved.get(pointer);
        if (ptr_res_opt == null) {
            _.last_error = .InvalidStorePointer(pointer);
            return error.InvalidFunction;
        }
        const ptr_res = ptr_res_opt.?;
        const val_res_opt = resolved.get(value);
        if (val_res_opt == null) {
            _.last_error = .InvalidStoreValue(value);
            return error.InvalidFunction;
        }
        const val_res = val_res_opt.?;
        const ptr_inner = ptr_res.innerWith(&module.types);
        const val_inner = val_res.innerWith(&module.types);

        let ok_ptr = false;
        let types_match = false;
        switch (ptr_inner) {
            .Pointer { base, space } => {
                if (space.isWriteable() && base.index() < module.types.len()) {
                    ok_ptr = true;
                    types_match = compareTypes(module.types.get(base).inner, val_inner, &module.types);
                    if (tf := type_flags.get(base)) {
                        if (!tf.contains(TypeFlags.SIZED)) {
                            ok_ptr = false;
                        }
                    }
                }
            },
            .ValuePointer { size, scalar, space } => {
                if (space.isWriteable()) {
                    ok_ptr = true;
                    const expected: TypeInner = if (vs := size)
                        .Vector { size: vs, scalar: scalar }
                    else
                        .Scalar(scalar);
                    types_match = compareTypes(expected, val_inner, &module.types);
                }
            },
            else => {},
        }
        if (!ok_ptr) {
            _.last_error = .InvalidStorePointer(pointer);
            return error.InvalidFunction;
        }
        if (!types_match) {
            _.last_error = .InvalidStoreTypes { pointer: pointer, value: value };
            return error.InvalidFunction;
        }
    }

    fn validateImageStoreStmt(
        *_,
        module: *const Module,
        resolved: *const HandleVec(Expression, TypeResolution),
        image: Handle(Expression),
        coordinate: Handle(Expression),
        value: Handle(Expression),
    ): FuncValidationErr!void {
        const img_res_opt = resolved.get(image);
        if (img_res_opt == null) {
            _.last_error = .InvalidImageStore(image);
            return error.InvalidFunction;
        }
        const img_res = img_res_opt.?;
        const coord_res_opt = resolved.get(coordinate);
        if (coord_res_opt == null) {
            _.last_error = .InvalidImageStore(coordinate);
            return error.InvalidFunction;
        }
        const coord_res = coord_res_opt.?;
        if (resolved.get(value) == null) {
            _.last_error = .InvalidImageStore(value);
            return error.InvalidFunction;
        }
        let ok = false;
        let expected_dim: ImageDimension = .D2;
        switch (img_res.innerWith(&module.types)) {
            .Image { dim, class: img_class } => {
                expected_dim = dim;
                switch (img_class) {
                    .Storage { access } => ok = access.contains(StorageAccess.STORE),
                    else => {},
                }
            },
            else => {},
        }
        if (!ok || !matchesIntVectorOrScalar(coord_res.innerWith(&module.types), expected_dim.requiredCoordinateSize())) {
            _.last_error = .InvalidImageStore(image);
            return error.InvalidFunction;
        }
    }

    fn validateAtomicStmt(
        *_,
        module: *const Module,
        resolved: *const HandleVec(Expression, TypeResolution),
        in_scope: *HandleSet(Expression),
        pointer: Handle(Expression),
        fun: AtomicFunction,
        value: Handle(Expression),
        result: Handle(Expression)?,
    ): FuncValidationErr!void {
        const ptr_res_opt = resolved.get(pointer);
        if (ptr_res_opt == null) {
            _.last_error = .InvalidAtomic(.InvalidPointer(pointer));
            return error.InvalidFunction;
        }
        const ptr_res = ptr_res_opt.?;
        const val_res_opt = resolved.get(value);
        if (val_res_opt == null) {
            _.last_error = .InvalidAtomic(.InvalidOperand(value));
            return error.InvalidFunction;
        }
        const val_res = val_res_opt.?;
        let atomic_sc: Scalar? = null;
        switch (ptr_res.innerWith(&module.types)) {
            .Pointer { base, space } => {
                if (space == .Storage || space == .WorkGroup) {
                    if (base.index() < module.types.len()) {
                        switch (module.types.get(base).inner) {
                            .Atomic(sc) => atomic_sc = sc,
                            else => {},
                        }
                    }
                }
            },
            else => {},
        }
        const sc_opt = atomic_sc;
        if (sc_opt == null) {
            _.last_error = .InvalidAtomic(.InvalidPointer(pointer));
            return error.InvalidFunction;
        }
        const sc = sc_opt.?;
        if (sc.width == 8 && !_.capabilities.contains(Capabilities.SHADER_INT64_ATOMIC_ALL_OPS)) {
            _.last_error = .InvalidAtomic(.MissingCapability(Capabilities.SHADER_INT64_ATOMIC_ALL_OPS));
            return error.MissingCapability;
        }
        if (sc.kind == .Float && !_.capabilities.contains(Capabilities.SHADER_FLOAT32_ATOMIC)) {
            _.last_error = .InvalidAtomic(.MissingCapability(Capabilities.SHADER_FLOAT32_ATOMIC));
            return error.MissingCapability;
        }
        if (!compareTypes(val_res.innerWith(&module.types), .Scalar(sc), &module.types)) {
            _.last_error = .InvalidAtomic(.InvalidOperand(value));
            return error.InvalidFunction;
        }
        switch (fun) {
            .Exchange { compare } => {
                if (cmp := compare) {
                    const cmp_res_opt = resolved.get(cmp);
                    if (cmp_res_opt == null) {
                        _.last_error = .InvalidAtomic(.InvalidOperand(cmp));
                        return error.InvalidFunction;
                    }
                    const cmp_res = cmp_res_opt.?;
                    if (!compareTypes(cmp_res.innerWith(&module.types), .Scalar(sc), &module.types)) {
                        _.last_error = .InvalidAtomic(.InvalidOperand(cmp));
                        return error.InvalidFunction;
                    }
                }
            },
            else => {},
        }
        if (r := result) {
            if (!in_scope.insert(r)) {
                _.last_error = .ExpressionAlreadyInScope(r);
                return error.InvalidFunction;
            }
        }
    }

    fn validateImageAtomicStmt(
        *_,
        module: *const Module,
        resolved: *const HandleVec(Expression, TypeResolution),
        image: Handle(Expression),
        value: Handle(Expression),
    ): FuncValidationErr!void {
        if (!_.capabilities.contains(Capabilities.TEXTURE_ATOMIC)) {
            _.last_error = .InvalidAtomic(.MissingCapability(Capabilities.TEXTURE_ATOMIC));
            return error.MissingCapability;
        }
        const img_res_opt = resolved.get(image);
        if (img_res_opt == null) {
            _.last_error = .InvalidAtomic(.InvalidPointer(image));
            return error.InvalidFunction;
        }
        const img_res = img_res_opt.?;
        if (resolved.get(value) == null) {
            _.last_error = .InvalidAtomic(.InvalidOperand(value));
            return error.InvalidFunction;
        }
        let ok = false;
        switch (img_res.innerWith(&module.types)) {
            .Image { class: img_class } => {
                switch (img_class) {
                    .Storage { access } => ok = access.contains(StorageAccess.ATOMIC),
                    else => {},
                }
            },
            else => {},
        }
        if (!ok) {
            _.last_error = .InvalidAtomic(.InvalidPointer(image));
            return error.InvalidFunction;
        }
    }

    fn validateWorkGroupUniformLoadStmt(
        *_,
        module: *const Module,
        resolved: *const HandleVec(Expression, TypeResolution),
        in_scope: *HandleSet(Expression),
        pointer: Handle(Expression),
        result: Handle(Expression),
    ): FuncValidationErr!void {
        const ptr_res_opt = resolved.get(pointer);
        if (ptr_res_opt == null) {
            _.last_error = .InvalidWorkGroupUniformLoad(pointer);
            return error.InvalidFunction;
        }
        const ptr_res = ptr_res_opt.?;
        if (ptr_res.innerWith(&module.types).pointerSpace() != .WorkGroup) {
            _.last_error = .InvalidWorkGroupUniformLoad(pointer);
            return error.InvalidFunction;
        }
        if (!in_scope.insert(result)) {
            _.last_error = .ExpressionAlreadyInScope(result);
            return error.InvalidFunction;
        }
    }

    fn validateCallStmt(
        *_,
        module: *const Module,
        resolved: *const HandleVec(Expression, TypeResolution),
        callee_infos: *const HandleVec(Function, FunctionInfo),
        in_scope: *HandleSet(Expression),
        callee_h: Handle(Function),
        arguments: []const Handle(Expression),
        result: Handle(Expression)?,
    ): FuncValidationErr!ShaderStages {
        if (callee_h.index() >= module.functions.len()) {
            _.last_error = .InvalidCall {
                function: callee_h,
                err: .ExpressionMismatch(result),
            };
            return error.InvalidFunction;
        }
        const callee = module.functions.getConstPtr(callee_h);
        if (arguments.len != callee.arguments.items.len) {
            _.last_error = .InvalidCall {
                function: callee_h,
                err: .ArgumentCountMismatch {
                    required: callee.arguments.items.len,
                    seen: arguments.len,
                },
            };
            return error.InvalidFunction;
        }
        let ai: usize = 0;
        while (ai < arguments.len) {
            const arg_res_opt = resolved.get(arguments[ai]);
            if (arg_res_opt == null) {
                _.last_error = .InvalidCall {
                    function: callee_h,
                    err: .ArgumentTypeMismatch { index: ai },
                };
                return error.InvalidFunction;
            }
            const arg_res = arg_res_opt.?;
            const param_ty = callee.arguments.items[ai].ty;
            if (param_ty.index() < module.types.len()) {
                if (!compareTypes(arg_res.innerWith(&module.types), module.types.get(param_ty).inner, &module.types)) {
                    _.last_error = .InvalidCall {
                        function: callee_h,
                        err: .ArgumentTypeMismatch { index: ai },
                    };
                    return error.InvalidFunction;
                }
            }
            ai += 1;
        }

        if (callee.result != null) {
            if (r := result) {
                if (!in_scope.insert(r)) {
                    _.last_error = .InvalidCall {
                        function: callee_h,
                        err: .ResultAlreadyInScope(r),
                    };
                    return error.InvalidFunction;
                }
            } else {
                _.last_error = .InvalidCall {
                    function: callee_h,
                    err: .ExpressionMismatch(null),
                };
                return error.InvalidFunction;
            }
        } else if (r := result) {
            _.last_error = .InvalidCall {
                function: callee_h,
                err: .ExpressionMismatch(r),
            };
            return error.InvalidFunction;
        }

        if (callee_h.index() < callee_infos.len()) {
            return callee_infos.getConstPtr(callee_h).available_stages;
        }
        return ShaderStages.ALL;
    }
}

// ============================================================================
// Internal Type Helper Predicates
// ============================================================================

fn isBoolScalar(inner: TypeInner): bool {
    return switch (inner) {
        .Scalar(sc) => sc.kind == .Bool,
        else => false,
    };
}

fn isIntScalar(inner: TypeInner): bool {
    return switch (inner) {
        .Scalar(sc) => sc.isInt(),
        else => false,
    };
}

fn isFloatScalar(inner: TypeInner): bool {
    return switch (inner) {
        .Scalar(sc) => sc.kind == .Float,
        else => false,
    };
}

fn matchesFloatVectorOrScalar(inner: TypeInner, expected_size: VectorSize?): bool {
    if (vs := expected_size) {
        return switch (inner) {
            .Vector { size, scalar } => size == vs && scalar.kind == .Float,
            else => false,
        };
    }
    return isFloatScalar(inner);
}

fn matchesIntVectorOrScalar(inner: TypeInner, expected_size: VectorSize?): bool {
    if (vs := expected_size) {
        return switch (inner) {
            .Vector { size, scalar } => size == vs && scalar.isInt(),
            else => false,
        };
    }
    return isIntScalar(inner);
}

fn scalarOrVecBitWidth(inner: TypeInner): u32 {
    return switch (inner) {
        .Scalar(sc) => u32(sc.width) * 8,
        .Vector { size, scalar } => u32(size.asUsize()) * u32(scalar.width) * 8,
        else => 0,
    };
}

fn isDynamicallyIndexable(inner: TypeInner, types: *const UniqueArena(Type)): bool {
    let target = inner;
    switch (target) {
        .Pointer { base } => {
            if (base.index() < types.len()) {
                target = types.get(base).inner;
            }
        },
        else => {},
    }
    return switch (target) {
        .Vector | .Matrix | .Array | .BindingArray => true,
        .ValuePointer { size } => size != null,
        else => false,
    };
}
