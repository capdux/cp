// Expression type resolution (`TypeResolution`, `ResolveContext`, `Typifier`, `ResolveError`).
// Ported from `naga-31.0.1/src/proc/typifier.rs`.

const std = @import("std");
import { Handle, Arena, UniqueArena, HandleVec } from "./arena.cp";
import {
    Type,
    TypeInner,
    Scalar,
    ScalarKind,
    VectorSize,
    AddressSpace,
    ImageDimension,
    ImageClass,
} from "./ir_types.cp";
import {
    Expression,
    Constant,
    Override,
    GlobalVariable,
    LocalVariable,
    UnaryOperator,
    BinaryOperator,
    MathFunction,
    RelationalFunction,
    ImageQuery,
    HitObjectQuery,
} from "./ir_expr.cp";
import {
    Function,
    FunctionArgument,
    SpecialTypes,
    PredeclaredType,
    Module,
} from "./ir_stmt.cp";

/// The resolved type of an expression: either a handle into `Module.types` or an inline `TypeInner`.
/// Mirrors `naga::proc::TypeResolution`.
pub enum TypeResolution {
    Handle: Handle(Type),
    Value: TypeInner,

    fn handle(): Handle(Type)? {
        return switch (_) {
            .Handle(h) => h,
            .Value => null,
        };
    }

    fn innerWith(types: *const UniqueArena(Type)): TypeInner {
        return switch (_) {
            .Handle(h) => types.get(h).inner,
            .Value(v) => v,
        };
    }

    fn scalar(types: *const UniqueArena(Type)): Scalar? {
        return _.innerWith(types).scalar();
    }

    fn eql(other: TypeResolution, types: *const UniqueArena(Type)): bool {
        return switch (_) {
            .Handle(a) => switch (other) {
                .Handle(b) => a.eql(b) || types.get(a).inner.nonStructEquivalent(types.get(b).inner, types),
                .Value(vb) => types.get(a).inner.nonStructEquivalent(vb, types),
            },
            .Value(va) => switch (other) {
                .Handle(b) => va.nonStructEquivalent(types.get(b).inner, types),
                .Value(vb) => va.nonStructEquivalent(vb, types),
            },
        };
    }
}

/// Errors that can occur during expression type resolution.
/// Mirrors `naga::proc::ResolveError`.
pub enum ResolveError {
    OutOfBoundsIndex: {
        expr: Handle(Expression),
        index: u32,
    },
    OutOfBoundsAccess: {
        expr: Handle(Expression),
    },
    InvalidOperand: {
        name: string,
        expr: Handle(Expression),
    },
    FunctionReturnsVoid: Handle(Function),
    IncompatibleOperands: string,
    MissingSpecialType: string,
    UnsupportedExpression,
}

/// Error set for `ResolveContext.resolve` and `Typifier.grow`.
pub err ResolveErr {
    OutOfBoundsIndex,
    OutOfBoundsAccess,
    InvalidOperand,
    FunctionReturnsVoid,
    IncompatibleOperands,
    MissingSpecialType,
    UnsupportedExpression,
    OutOfMemory,
}

/// Read-only context required to resolve the type of an `Expression`.
/// Mirrors `naga::proc::ResolveContext`.
pub struct ResolveContext {
    constants: *const Arena(Constant),
    overrides: *const Arena(Override),
    types: *const UniqueArena(Type),
    special_types: *const SpecialTypes,
    global_vars: *const Arena(GlobalVariable),
    local_vars: (*const Arena(LocalVariable))? = null,
    functions: *const Arena(Function),
    arguments: []const FunctionArgument = [],

    static fn withLocals(
        module: *const Module,
        local_vars: *const Arena(LocalVariable),
        arguments: []const FunctionArgument,
    ): ResolveContext {
        return ResolveContext{
            constants: &module.constants,
            overrides: &module.overrides,
            types: &module.types,
            special_types: &module.special_types,
            global_vars: &module.global_variables,
            local_vars: local_vars,
            functions: &module.functions,
            arguments: arguments,
        };
    }

    static fn globalOnly(module: *const Module): ResolveContext {
        return ResolveContext{
            constants: &module.constants,
            overrides: &module.overrides,
            types: &module.types,
            special_types: &module.special_types,
            global_vars: &module.global_variables,
            local_vars: null,
            functions: &module.functions,
            arguments: [],
        };
    }

    /// Resolves the `TypeResolution` of `expr` using previously resolved subexpression types in `past`.
    fn resolve(
        expr: Expression,
        past: *const HandleVec(Expression, TypeResolution),
    ): TypeResolution! {
        return switch (expr) {
            .Literal(lit) => .Value(.Scalar(lit.scalar())),
            .Constant(h) => .Handle(_.constants.get(h).ty),
            .Override(h) => .Handle(_.overrides.get(h).ty),
            .ZeroValue(ty) => .Handle(ty),
            .Compose { ty } => .Handle(ty),
            .Access { base } => try _.resolveAccess(base, null, past),
            .AccessIndex { base, index } => try _.resolveAccess(base, index, past),
            .Splat { size, value } => blk: {
                const val_inner = past.get(value).innerWith(_.types);
                const sc = val_inner.scalar() ?? return error.InvalidOperand;
                break :blk .Value(.Vector { size: size, scalar: sc });
            },
            .Swizzle { size, vector } => blk: {
                const vec_inner = past.get(vector).innerWith(_.types);
                const sc = vec_inner.scalar() ?? return error.InvalidOperand;
                break :blk .Value(.Vector { size: size, scalar: sc });
            },
            .FunctionArgument(idx) => blk: {
                if (usize(idx) >= _.arguments.len) {
                    return error.OutOfBoundsIndex;
                }
                break :blk .Handle(_.arguments[usize(idx)].ty);
            },
            .GlobalVariable(h) => blk: {
                const gv = _.global_vars.get(h);
                if (gv.space == .Handle) {
                    break :blk .Handle(gv.ty);
                }
                break :blk .Value(.Pointer { base: gv.ty, space: gv.space });
            },
            .LocalVariable(h) => blk: {
                const lvs = _.local_vars ?? return error.InvalidOperand;
                const lv = lvs.get(h);
                break :blk .Value(.Pointer { base: lv.ty, space: .Function });
            },
            .Load { pointer } => blk: {
                const ptr_inner = past.get(pointer).innerWith(_.types);
                break :blk switch (ptr_inner) {
                    .Pointer { base } => switch (_.types.get(base).inner) {
                        .Atomic(s) => .Value(.Scalar(s)),
                        else => .Handle(base),
                    },
                    .ValuePointer { size, scalar } => if (vs := size) .Value(.Vector { size: vs, scalar: scalar }) else .Value(.Scalar(scalar)),
                    else => return error.InvalidOperand,
                };
            },
            .ImageSample { image, gather, depth_ref } => blk: {
                const img_inner = past.get(image).innerWith(_.types);
                switch (img_inner) {
                    .Image { class: img_class } => {
                        if (depth_ref != null && gather == null) {
                            break :blk .Value(.Scalar(Scalar.F32));
                        }
                        const kind = img_class.sampledKind() ?? ScalarKind.Float;
                        break :blk .Value(.Vector { size: .Quad, scalar: Scalar.new(kind, 4) });
                    },
                    else => return error.InvalidOperand,
                }
            },
            .ImageLoad { image } => blk: {
                const img_inner = past.get(image).innerWith(_.types);
                switch (img_inner) {
                    .Image { class: img_class } => switch (img_class) {
                        .Depth => break :blk .Value(.Scalar(Scalar.F32)),
                        .Sampled { kind } => break :blk .Value(.Vector { size: .Quad, scalar: Scalar.new(kind, 4) }),
                        .External => break :blk .Value(.Vector { size: .Quad, scalar: Scalar.F32 }),
                        .Storage { format } => break :blk .Value(.Vector { size: .Quad, scalar: format.scalar() }),
                    },
                    else => return error.InvalidOperand,
                }
            },
            .ImageQuery { image, query } => blk: {
                const img_inner = past.get(image).innerWith(_.types);
                switch (img_inner) {
                    .Image { dim } => switch (query) {
                        .Size => {
                            if (dim == .D1) {
                                break :blk .Value(.Scalar(Scalar.U32));
                            } else if (dim == .D2 || dim == .Cube) {
                                break :blk .Value(.Vector { size: .Bi, scalar: Scalar.U32 });
                            } else {
                                break :blk .Value(.Vector { size: .Tri, scalar: Scalar.U32 });
                            }
                        },
                        .NumLevels | .NumLayers | .NumSamples => break :blk .Value(.Scalar(Scalar.U32)),
                    },
                    else => return error.InvalidOperand,
                }
            },
            .Unary { expr: sub } => past.get(sub),
            .Binary { op, left, right } => try _.resolveBinary(op, left, right, past),
            .Select { accept } => past.get(accept),
            .Derivative { expr: sub } => past.get(sub),
            .Relational { fun, argument } => blk: {
                const arg_inner = past.get(argument).innerWith(_.types);
                switch (fun) {
                    .All | .Any => break :blk .Value(.Scalar(Scalar.BOOL)),
                    .IsNan | .IsInf => switch (arg_inner) {
                        .Scalar => break :blk .Value(.Scalar(Scalar.BOOL)),
                        .Vector { size } => break :blk .Value(.Vector { size: size, scalar: Scalar.BOOL }),
                        else => return error.InvalidOperand,
                    },
                }
            },
            .Math { fun, arg, arg1 } => try _.resolveMath(fun, arg, arg1, past),
            .As { expr: sub, target } => blk: {
                const sub_inner = past.get(sub).innerWith(_.types);
                break :blk switch (sub_inner) {
                    .Scalar => .Value(.Scalar(target)),
                    .Vector { size } => .Value(.Vector { size: size, scalar: target }),
                    .Matrix { columns, rows } => .Value(.Matrix { columns: columns, rows: rows, scalar: target }),
                    else => return error.InvalidOperand,
                };
            },
            .Bitcast { ty } => .Handle(ty),
            .CallResult(fref) => blk: {
                const fh = Function.fromRef(fref);
                const f = _.functions.getConstPtr(fh);
                if (res := f.result) {
                    break :blk .Handle(res.ty);
                }
                return error.FunctionReturnsVoid;
            },
            .AtomicResult { ty } => .Handle(ty),
            .WorkGroupUniformLoadResult { ty } => .Handle(ty),
            .ArrayLength => .Value(.Scalar(Scalar.U32)),
            .RayQueryVertexPositions => blk: {
                if (h := _.special_types.ray_vertex_return) {
                    break :blk .Handle(h);
                }
                return error.MissingSpecialType;
            },
            .RayQueryProceedResult => .Value(.Scalar(Scalar.BOOL)),
            .RayQueryGetIntersection => blk: {
                if (h := _.special_types.ray_intersection) {
                    break :blk .Handle(h);
                }
                return error.MissingSpecialType;
            },
            .HitObjectQuery { query } => switch (query) {
                .IsEmpty | .IsHit | .IsMiss => .Value(.Scalar(Scalar.BOOL)),
                .Intersection => blk: {
                    if (h := _.special_types.ray_intersection) {
                        break :blk .Handle(h);
                    }
                    return error.MissingSpecialType;
                },
            },
            .SubgroupBallotResult => .Value(.Vector { size: .Quad, scalar: Scalar.U32 }),
            .SubgroupOperationResult { ty } => .Handle(ty),
            .CooperativeLoad { columns, rows, role, data } => blk: {
                const ptr_inner = past.get(data.pointer).innerWith(_.types);
                const sc = ptr_inner.scalar() ?? Scalar.F32;
                break :blk .Value(.CooperativeMatrix {
                    columns: columns,
                    rows: rows,
                    scalar: sc,
                    role: role,
                });
            },
            .CooperativeMultiplyAdd { c } => past.get(c),
        };
    }

    fn resolveAccess(
        base: Handle(Expression),
        const_index: u32?,
        past: *const HandleVec(Expression, TypeResolution),
    ): TypeResolution! {
        const base_inner = past.get(base).innerWith(_.types);
        return switch (base_inner) {
            .Vector { scalar } => .Value(.Scalar(scalar)),
            .Matrix { rows, scalar } => .Value(.Vector { size: rows, scalar: scalar }),
            .Array { base: elem_ty } => .Handle(elem_ty),
            .BindingArray { base: elem_ty } => .Handle(elem_ty),
            .Struct { members } => blk: {
                const idx = const_index ?? return error.InvalidOperand;
                if (usize(idx) >= members.len) {
                    return error.OutOfBoundsIndex;
                }
                break :blk .Handle(members[usize(idx)].ty);
            },
            .ValuePointer { size, scalar, space } => blk: {
                if (size != null) {
                    break :blk .Value(.ValuePointer { size: null, scalar: scalar, space: space });
                }
                return error.InvalidOperand;
            },
            .Pointer { base: ptr_base, space } => blk: {
                const pointed = _.types.get(ptr_base).inner;
                break :blk switch (pointed) {
                    .Vector { scalar } => .Value(.ValuePointer { size: null, scalar: scalar, space: space }),
                    .Matrix { rows, scalar } => .Value(.ValuePointer { size: rows, scalar: scalar, space: space }),
                    .Array { base: elem_ty } => .Value(.Pointer { base: elem_ty, space: space }),
                    .BindingArray { base: elem_ty } => .Value(.Pointer { base: elem_ty, space: space }),
                    .Struct { members } => struct_blk: {
                        const idx = const_index ?? return error.InvalidOperand;
                        if (usize(idx) >= members.len) {
                            return error.OutOfBoundsIndex;
                        }
                        break :struct_blk .Value(.Pointer { base: members[usize(idx)].ty, space: space });
                    },
                    else => return error.InvalidOperand,
                };
            },
            else => return error.InvalidOperand,
        };
    }

    fn resolveBinary(
        op: BinaryOperator,
        left: Handle(Expression),
        right: Handle(Expression),
        past: *const HandleVec(Expression, TypeResolution),
    ): TypeResolution! {
        const left_res = past.get(left);
        const right_res = past.get(right);
        const left_inner = left_res.innerWith(_.types);
        const right_inner = right_res.innerWith(_.types);

        if (op.isComparison()) {
            return switch (left_inner) {
                .Scalar => .Value(.Scalar(Scalar.BOOL)),
                .Vector { size } => .Value(.Vector { size: size, scalar: Scalar.BOOL }),
                else => return error.IncompatibleOperands,
            };
        }

        if (op == .Multiply) {
            return switch (left_inner) {
                .Scalar => right_res,
                .Vector { size: lv_size, scalar } => switch (right_inner) {
                    .Scalar => .Value(.Vector { size: lv_size, scalar: scalar }),
                    .Vector => .Value(.Vector { size: lv_size, scalar: scalar }),
                    .Matrix { columns } => .Value(.Vector { size: columns, scalar: scalar }),
                    else => return error.IncompatibleOperands,
                },
                .Matrix { columns: l_cols, rows: l_rows, scalar } => switch (right_inner) {
                    .Scalar => .Value(.Matrix { columns: l_cols, rows: l_rows, scalar: scalar }),
                    .Vector => .Value(.Vector { size: l_rows, scalar: scalar }),
                    .Matrix { columns: r_cols } => .Value(.Matrix { columns: r_cols, rows: l_rows, scalar: scalar }),
                    else => return error.IncompatibleOperands,
                },
                else => return error.IncompatibleOperands,
            };
        }

        // Standard elementwise arithmetic, bitwise, shift, logical
        return switch (left_inner) {
            .Scalar => switch (right_inner) {
                .Vector { size, scalar } => .Value(.Vector { size: size, scalar: scalar }),
                .Matrix { columns, rows, scalar } => .Value(.Matrix { columns: columns, rows: rows, scalar: scalar }),
                else => left_res,
            },
            else => left_res,
        };
    }

    fn resolveMath(
        fun: MathFunction,
        arg: Handle(Expression),
        arg1: Handle(Expression)?,
        past: *const HandleVec(Expression, TypeResolution),
    ): TypeResolution! {
        const arg_res = past.get(arg);
        const arg_inner = arg_res.innerWith(_.types);

        return switch (fun) {
            .Dot | .Distance | .Length | .Determinant => blk: {
                const sc = arg_inner.scalar() ?? return error.InvalidOperand;
                break :blk .Value(.Scalar(sc));
            },
            .Dot4I8Packed => .Value(.Scalar(Scalar.I32)),
            .Dot4U8Packed => .Value(.Scalar(Scalar.U32)),
            .Outer => blk: {
                const a1 = arg1 ?? return error.InvalidOperand;
                const a1_inner = past.get(a1).innerWith(_.types);
                switch (arg_inner) {
                    .Vector { size: rows, scalar } => switch (a1_inner) {
                        .Vector { size: cols } => break :blk .Value(.Matrix { columns: cols, rows: rows, scalar: scalar }),
                        else => return error.IncompatibleOperands,
                    },
                    else => return error.InvalidOperand,
                }
            },
            .Transpose => switch (arg_inner) {
                .Matrix { columns, rows, scalar } => .Value(.Matrix { columns: rows, rows: columns, scalar: scalar }),
                else => return error.InvalidOperand,
            },
            .Modf => blk: {
                const vs: VectorSize? = switch (arg_inner) {
                    .Vector { size } => size,
                    else => null,
                };
                const sc = arg_inner.scalar() ?? return error.InvalidOperand;
                if (h := _.special_types.getPredeclared(.ModfResult { size: vs, scalar: sc })) {
                    break :blk .Handle(h);
                }
                return error.MissingSpecialType;
            },
            .Frexp => blk: {
                const vs: VectorSize? = switch (arg_inner) {
                    .Vector { size } => size,
                    else => null,
                };
                const sc = arg_inner.scalar() ?? return error.InvalidOperand;
                if (h := _.special_types.getPredeclared(.FrexpResult { size: vs, scalar: sc })) {
                    break :blk .Handle(h);
                }
                return error.MissingSpecialType;
            },
            .Pack4x8snorm | .Pack4x8unorm | .Pack2x16snorm | .Pack2x16unorm | .Pack2x16float | .Pack4xI8 | .Pack4xU8 | .Pack4xI8Clamp | .Pack4xU8Clamp => .Value(.Scalar(Scalar.U32)),
            .Unpack4x8snorm | .Unpack4x8unorm => .Value(.Vector { size: .Quad, scalar: Scalar.F32 }),
            .Unpack2x16snorm | .Unpack2x16unorm | .Unpack2x16float => .Value(.Vector { size: .Bi, scalar: Scalar.F32 }),
            .Unpack4xI8 => .Value(.Vector { size: .Quad, scalar: Scalar.I32 }),
            .Unpack4xU8 => .Value(.Vector { size: .Quad, scalar: Scalar.U32 }),
            else => arg_res,
        };
    }
}

/// Incrementally resolves and caches `TypeResolution` for every expression in an `Arena(Expression)`.
/// Mirrors `naga::proc::Typifier`.
pub struct Typifier {
    resolutions: HandleVec(Expression, TypeResolution) = HandleVec(Expression, TypeResolution).init(),

    static fn init(): Typifier {
        return Typifier{
            resolutions: HandleVec(Expression, TypeResolution).init(),
        };
    }

    fn deinit(*_, allocator: std.mem.Allocator) {
        _.resolutions.deinit(allocator);
    }

    fn clear(*_) {
        _.resolutions.clear();
    }

    fn len(): usize {
        return _.resolutions.len();
    }

    fn get(handle: Handle(Expression)): TypeResolution {
        return _.resolutions.get(handle);
    }

    fn getInner(handle: Handle(Expression), types: *const UniqueArena(Type)): TypeInner {
        return _.resolutions.get(handle).innerWith(types);
    }

    /// Resolves all expressions up to and including `expr_handle`.
    fn grow(
        *_,
        allocator: std.mem.Allocator,
        expr_handle: Handle(Expression),
        expressions: *const Arena(Expression),
        ctx: *const ResolveContext,
    ): void! {
        const target = expr_handle.index() + 1;
        while (_.resolutions.len() < target) {
            const h = Handle(Expression).fromUsize(_.resolutions.len());
            const expr = expressions.get(h);
            const res = try ctx.resolve(expr, &_.resolutions);
            try _.resolutions.insert(allocator, h, res);
        }
    }

    /// Resolves all expressions in `expressions`.
    fn resolveAll(
        *_,
        allocator: std.mem.Allocator,
        expressions: *const Arena(Expression),
        ctx: *const ResolveContext,
    ): void! {
        if (expressions.len() == 0) {
            return;
        }
        try _.grow(allocator, Handle(Expression).fromUsize(expressions.len() - 1), expressions, ctx);
    }

    /// Invalidates cached resolutions from `handle` onward (after mutating expressions).
    fn invalidate(*_, handle: Handle(Expression)) {
        const idx = handle.index();
        if (idx < _.resolutions.inner.items.len) {
            _.resolutions.inner.items.len = idx;
        }
    }
}
