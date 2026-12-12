// Function, expression, statement, control-flow, and uniformity analysis & validation.
// Ported from `naga-31.0.1/src/valid/{analyzer,expression,function,compose}.rs`.

const std = @import("std");
import { Handle, Range, Arena, UniqueArena, HandleVec } from "./arena.cp";
import {
    Type,
    TypeInner,
    Scalar,
    ScalarKind,
    VectorSize,
    AddressSpace,
    StorageAccess,
    ImageClass,
} from "./ir_types.cp";
import {
    Expression,
    Literal,
    GlobalVariable,
    LocalVariable,
    UnaryOperator,
    BinaryOperator,
    MathFunction,
    RelationalFunction,
    SampleLevel,
} from "./ir_expr.cp";
import {
    Statement,
    Block,
    SwitchCase,
    SwitchValue,
    Barrier,
    Function,
    Module,
    GlobalUse,
} from "./ir_stmt.cp";
import { TypeResolution, ResolveContext } from "./proc_typifier.cp";
import { compareTypes } from "./proc_emitter.cp";
import {
    ValidationFlags,
    Capabilities,
    TypeFlags,
    ShaderStages,
    UniformityRequirements,
    Uniformity,
    ExpressionInfo,
    FunctionInfo,
    SamplingKey,
    ExpressionError,
    FunctionError,
    ValidationErr,
} from "./valid_types.cp";

/// Control-flow context while validating nested blocks/statements.
struct ControlFlowCtx {
    in_loop: bool = false,
    in_switch: bool = false,
    in_continuing: bool = false,
    in_non_uniform: bool = false,
    has_return_value: bool = false,
    return_type: Handle(Type)? = null,
}

/// Validates and analyzes a single `Function` or `EntryPoint` body,
/// producing its `FunctionInfo` (expression types, ref counts, global uses,
/// available stages, sampling pairs, and uniformity).
pub struct FunctionAnalyzer {
    flags: ValidationFlags,
    capabilities: Capabilities,
    last_error: FunctionError? = null,

    static fn init(flags: ValidationFlags, capabilities: Capabilities): FunctionAnalyzer {
        return FunctionAnalyzer{
            flags: flags,
            capabilities: capabilities,
            last_error: null,
        };
    }

    /// Analyzes and validates `func` against `module`, `type_flags`, and already-analyzed `callee_infos`.
    fn analyze(
        *_,
        allocator: std.mem.Allocator,
        module: *const Module,
        func: *const Function,
        type_flags: *const HandleVec(Type, TypeFlags),
        callee_infos: *const HandleVec(Function, FunctionInfo),
    ): FunctionInfo! {
        let info = FunctionInfo.init();
        errdefer info.deinit(allocator);

        // Initialize per-global usage table
        try info.global_uses.resize(allocator, module.global_variables.len());
        let gi: usize = 0;
        while (gi < info.global_uses.items.len) {
            info.global_uses.items[gi] = GlobalUse.EMPTY;
            gi += 1;
        }

        // Validate local variables
        let lv_idx: usize = 0;
        while (lv_idx < func.local_variables.len()) {
            const lv_h = Handle(LocalVariable).fromUsize(lv_idx);
            const lv = func.local_variables.get(lv_h);
            if (lv.ty.index() >= module.types.len()) {
                _.last_error = .LocalVariable { handle: lv_h, reason: "invalid type handle" };
                return error.InvalidFunction;
            }
            const tf = type_flags.get(lv.ty);
            if (!tf.contains(TypeFlags.DATA) || !tf.contains(TypeFlags.SIZED)) {
                // RayQuery and HitObject are permitted in Function address space
                const inner = module.types.get(lv.ty).inner;
                if (inner != .RayQuery && inner != .HitObject) {
                    _.last_error = .LocalVariable { handle: lv_h, reason: "local variable type is not sized data" };
                    return error.InvalidFunction;
                }
            }
            lv_idx += 1;
        }

        // Resolve and validate all expressions in topological order
        const resolve_ctx = ResolveContext.withLocals(
            module,
            &func.local_variables,
            func.arguments.items,
        );
        let resolved_types = HandleVec(Expression, TypeResolution).init();
        defer resolved_types.deinit(allocator);

        let expr_idx: usize = 0;
        while (expr_idx < func.expressions.len()) {
            const h = Handle(Expression).fromUsize(expr_idx);
            const expr = func.expressions.get(h);
            const res = resolve_ctx.resolve(expr, &resolved_types) catch {
                _.last_error = .Expression { handle: h, err: .InvalidBaseType(h) };
                return error.InvalidFunction;
            };
            try resolved_types.insert(allocator, h, res);

            let expr_info = ExpressionInfo{
                ty: res,
                ref_count: 0,
                non_uniform_result: null,
                emitted: expr.needsPreEmit(),
            };

            if (_.flags.contains(ValidationFlags.EXPRESSIONS)) {
                try _.validateExpression(
                    allocator,
                    module,
                    func,
                    h,
                    expr,
                    &resolved_types,
                    callee_infos,
                    &info,
                    &expr_info,
                );
            }
            try info.expressions.append(allocator, expr_info);
            expr_idx += 1;
        }

        // Validate statement block & control flow
        if (_.flags.contains(ValidationFlags.BLOCKS)) {
            let cf = ControlFlowCtx{
                in_loop: false,
                in_switch: false,
                in_continuing: false,
                in_non_uniform: false,
                has_return_value: func.result != null,
                return_type: if (r := func.result) r.ty else null,
            };
            const terminates = try _.validateBlock(
                allocator,
                module,
                func,
                &func.body,
                &resolved_types,
                callee_infos,
                &info,
                cf,
            );
            if (func.result != null && !terminates) {
                _.last_error = .MissingReturn;
                return error.InvalidFunction;
            }
        }

        return info;
    }

    fn validateExpression(
        *_,
        allocator: std.mem.Allocator,
        module: *const Module,
        func: *const Function,
        handle: Handle(Expression),
        expr: Expression,
        resolved: *const HandleVec(Expression, TypeResolution),
        callee_infos: *const HandleVec(Function, FunctionInfo),
        info: *FunctionInfo,
        expr_info: *ExpressionInfo,
    ): void! {
        switch (expr) {
            .Literal(lit) => {
                if (lit.isNaN() || lit.isInfinite()) {
                    _.last_error = .Expression { handle: handle, err: .NonFiniteLiteral };
                    return error.InvalidFunction;
                }
                if (lit.scalar().isAbstract()) {
                    _.last_error = .Expression { handle: handle, err: .UnsupportedAbstractType };
                    return error.InvalidFunction;
                }
            },
            .Constant(ch) => {
                if (ch.index() >= module.constants.len()) {
                    _.last_error = .Expression { handle: handle, err: .DoesntExist };
                    return error.InvalidFunction;
                }
            },
            .Override(oh) => {
                if (oh.index() >= module.overrides.len()) {
                    _.last_error = .Expression { handle: handle, err: .DoesntExist };
                    return error.InvalidFunction;
                }
            },
            .ZeroValue(ty) => {
                if (ty.index() >= module.types.len()) {
                    _.last_error = .Expression { handle: handle, err: .DoesntExist };
                    return error.InvalidFunction;
                }
            },
            .Compose { ty, components } => {
                for (c of components) {
                    _.addRef(info, c, expr_info);
                }
                const inner = module.types.get(ty).inner;
                switch (inner) {
                    .Struct { members } => {
                        if (components.len != members.len) {
                            _.last_error = .Expression {
                                handle: handle,
                                err: .InvalidComposeLength { expected: members.len, actual: components.len },
                            };
                            return error.InvalidFunction;
                        }
                    },
                    .Array { size } => {
                        if (expected := size.constantLen()) {
                            if (components.len != usize(expected)) {
                                _.last_error = .Expression {
                                    handle: handle,
                                    err: .InvalidComposeLength { expected: usize(expected), actual: components.len },
                                };
                                return error.InvalidFunction;
                            }
                        }
                    },
                    else => {},
                }
            },
            .Access { base, index } => {
                _.addRef(info, base, expr_info);
                _.addRef(info, index, expr_info);
                const idx_inner = resolved.get(index).innerWith(&module.types);
                if (idx_sc := idx_inner.scalar()) {
                    if (!idx_sc.isInt()) {
                        _.last_error = .Expression { handle: handle, err: .InvalidIndexType(index) };
                        return error.InvalidFunction;
                    }
                } else {
                    _.last_error = .Expression { handle: handle, err: .InvalidIndexType(index) };
                    return error.InvalidFunction;
                }
            },
            .AccessIndex { base } => {
                _.addRef(info, base, expr_info);
            },
            .Splat { value } => {
                _.addRef(info, value, expr_info);
            },
            .Swizzle { size, vector, pattern } => {
                _.addRef(info, vector, expr_info);
                const vec_inner = resolved.get(vector).innerWith(&module.types);
                let invalid_base = false;
                switch (vec_inner) {
                    .Vector { size: src_size } => {
                        let i: usize = 0;
                        while (i < size.asUsize()) {
                            if (pattern[i].index() >= src_size.asUsize()) {
                                _.last_error = .Expression { handle: handle, err: .InvalidSwizzleComponent };
                                return error.InvalidFunction;
                            }
                            i += 1;
                        }
                    },
                    else => {
                        invalid_base = true;
                    },
                }
                if (invalid_base) {
                    _.last_error = .Expression { handle: handle, err: .InvalidBaseType(vector) };
                    return error.InvalidFunction;
                }
            },
            .FunctionArgument(idx) => {
                if (usize(idx) >= func.arguments.items.len) {
                    _.last_error = .Expression { handle: handle, err: .DoesntExist };
                    return error.InvalidFunction;
                }
                expr_info.non_uniform_result = handle;
            },
            .GlobalVariable(gh) => {
                if (gh.index() >= module.global_variables.len()) {
                    _.last_error = .Expression { handle: handle, err: .DoesntExist };
                    return error.InvalidFunction;
                }
                const gv = module.global_variables.get(gh);
                if (gv.space != .Uniform && gv.space != .Immediate) {
                    expr_info.non_uniform_result = handle;
                }
            },
            .LocalVariable(lh) => {
                if (lh.index() >= func.local_variables.len()) {
                    _.last_error = .Expression { handle: handle, err: .DoesntExist };
                    return error.InvalidFunction;
                }
                expr_info.non_uniform_result = handle;
            },
            .Load { pointer } => {
                _.addRef(info, pointer, expr_info);
                _.markGlobalUseFromPointer(func, pointer, info, GlobalUse.READ);
                const ptr_inner = resolved.get(pointer).innerWith(&module.types);
                if (space := ptr_inner.pointerSpace()) {
                    if (!space.access().contains(StorageAccess.LOAD)) {
                        _.last_error = .Expression { handle: handle, err: .InvalidLoadPointer(pointer) };
                        return error.InvalidFunction;
                    }
                } else {
                    _.last_error = .Expression { handle: handle, err: .InvalidLoadPointer(pointer) };
                    return error.InvalidFunction;
                }
            },
            .ImageSample { image, sampler, coordinate, array_index, offset, level, depth_ref } => {
                _.addRef(info, image, expr_info);
                _.addRef(info, sampler, expr_info);
                _.addRef(info, coordinate, expr_info);
                if (ai := array_index) _.addRef(info, ai, expr_info);
                if (off := offset) _.addRef(info, off, expr_info);
                if (dr := depth_ref) _.addRef(info, dr, expr_info);
                _.markGlobalUseFromExpr(func, image, info, GlobalUse.READ);
                _.markGlobalUseFromExpr(func, sampler, info, GlobalUse.READ);

                // Record image-sampler pair if both are globals
                if (img_gv := _.rootGlobal(func, image)) {
                    if (samp_gv := _.rootGlobal(func, sampler)) {
                        try info.addSamplingPair(allocator, SamplingKey{ image: img_gv, sampler: samp_gv });
                    }
                }

                switch (level) {
                    .Auto | .Bias => {
                        info.available_stages = info.available_stages.intersection(ShaderStages.FRAGMENT);
                        info.uniformity.requirements.insert(UniformityRequirements.IMPLICIT_LEVEL);
                    },
                    .Exact(lvl) => _.addRef(info, lvl, expr_info),
                    .Gradient { x, y } => {
                        _.addRef(info, x, expr_info);
                        _.addRef(info, y, expr_info);
                    },
                    .Zero => {},
                }
            },
            .ImageLoad { image, coordinate, array_index, sample, level } => {
                _.addRef(info, image, expr_info);
                _.addRef(info, coordinate, expr_info);
                if (ai := array_index) _.addRef(info, ai, expr_info);
                if (sp := sample) _.addRef(info, sp, expr_info);
                if (lv := level) _.addRef(info, lv, expr_info);
                _.markGlobalUseFromExpr(func, image, info, GlobalUse.READ);
            },
            .ImageQuery { image, query } => {
                _.addRef(info, image, expr_info);
                _.markGlobalUseFromExpr(func, image, info, GlobalUse.QUERY);
                switch (query) {
                    .Size { level } => {
                        if (lv := level) _.addRef(info, lv, expr_info);
                    },
                    else => {},
                }
            },
            .Unary { op, expr: sub } => {
                _.addRef(info, sub, expr_info);
                const sub_inner = resolved.get(sub).innerWith(&module.types);
                if (sc := sub_inner.scalar()) {
                    const ok = switch (op) {
                        .Negate => sc.kind == .Sint || sc.kind == .Float,
                        .LogicalNot => sc.kind == .Bool,
                        .BitwiseNot => sc.kind == .Sint || sc.kind == .Uint,
                    };
                    if (!ok) {
                        _.last_error = .Expression { handle: handle, err: .InvalidUnaryOperandType { op: op, expr: sub } };
                        return error.InvalidFunction;
                    }
                } else {
                    _.last_error = .Expression { handle: handle, err: .InvalidUnaryOperandType { op: op, expr: sub } };
                    return error.InvalidFunction;
                }
            },
            .Binary { op, left, right } => {
                _.addRef(info, left, expr_info);
                _.addRef(info, right, expr_info);
                const l_inner = resolved.get(left).innerWith(&module.types);
                const r_inner = resolved.get(right).innerWith(&module.types);
                if (l_inner.scalar() == null || r_inner.scalar() == null) {
                    _.last_error = .Expression {
                        handle: handle,
                        err: .InvalidBinaryOperandTypes { op: op, left: left, right: right },
                    };
                    return error.InvalidFunction;
                }
            },
            .Select { condition, accept, reject } => {
                _.addRef(info, condition, expr_info);
                _.addRef(info, accept, expr_info);
                _.addRef(info, reject, expr_info);
                const c_inner = resolved.get(condition).innerWith(&module.types);
                if (c_inner.scalarKind() != .Bool) {
                    _.last_error = .Expression { handle: handle, err: .InvalidSelectTypes };
                    return error.InvalidFunction;
                }
            },
            .Derivative { expr: sub } => {
                _.addRef(info, sub, expr_info);
                info.available_stages = info.available_stages.intersection(ShaderStages.FRAGMENT);
                info.uniformity.requirements.insert(UniformityRequirements.DERIVATIVE);
            },
            .Relational { argument } => {
                _.addRef(info, argument, expr_info);
            },
            .Math { arg, arg1, arg2, arg3 } => {
                _.addRef(info, arg, expr_info);
                if (a1 := arg1) _.addRef(info, a1, expr_info);
                if (a2 := arg2) _.addRef(info, a2, expr_info);
                if (a3 := arg3) _.addRef(info, a3, expr_info);
            },
            .As { expr: sub } => {
                _.addRef(info, sub, expr_info);
            },
            .Bitcast { expr: sub } => {
                _.addRef(info, sub, expr_info);
            },
            .CallResult(fref) => {
                const fh = Function.fromRef(fref);
                if (fh.index() < callee_infos.len()) {
                    const callee = callee_infos.getConstPtr(fh);
                    info.available_stages = info.available_stages.intersection(callee.available_stages);
                    if (callee.may_kill) info.may_kill = true;
                }
            },
            .ArrayLength(ptr) => {
                _.addRef(info, ptr, expr_info);
                _.markGlobalUseFromPointer(func, ptr, info, GlobalUse.QUERY);
            },
            .RayQueryVertexPositions { query } => {
                _.addRef(info, query, expr_info);
            },
            .RayQueryGetIntersection { query } => {
                _.addRef(info, query, expr_info);
            },
            .HitObjectQuery { hit_object } => {
                _.addRef(info, hit_object, expr_info);
            },
            .CooperativeLoad { data } => {
                _.addRef(info, data.pointer, expr_info);
                _.addRef(info, data.stride, expr_info);
            },
            .CooperativeMultiplyAdd { a, b, c } => {
                _.addRef(info, a, expr_info);
                _.addRef(info, b, expr_info);
                _.addRef(info, c, expr_info);
            },
            else => {},
        }
    }

    fn validateBlock(
        *_,
        allocator: std.mem.Allocator,
        module: *const Module,
        func: *const Function,
        block: *const Block,
        resolved: *const HandleVec(Expression, TypeResolution),
        callee_infos: *const HandleVec(Function, FunctionInfo),
        info: *FunctionInfo,
        cf: ControlFlowCtx,
    ): bool! {
        let terminated = false;
        for (stmt of block.slice()) {
            const stmt_term = try _.validateStatement(
                allocator,
                module,
                func,
                stmt,
                resolved,
                callee_infos,
                info,
                cf,
            );
            if (stmt_term) {
                terminated = true;
            }
        }
        return terminated;
    }

    fn validateStatement(
        *_,
        allocator: std.mem.Allocator,
        module: *const Module,
        func: *const Function,
        stmt: Statement,
        resolved: *const HandleVec(Expression, TypeResolution),
        callee_infos: *const HandleVec(Function, FunctionInfo),
        info: *FunctionInfo,
        cf: ControlFlowCtx,
    ): bool! {
        let terminated = false;
        switch (stmt) {
            .Emit(range) => {
                let it = range.iter();
                while (h := it.next()) {
                    if (h.index() >= info.expressions.items.len) {
                        _.last_error = .Expression { handle: h, err: .DoesntExist };
                        return error.InvalidFunction;
                    }
                    if (info.expressions.items[h.index()].emitted) {
                        _.last_error = .ExpressionAlreadyInScope(h);
                        return error.InvalidFunction;
                    }
                    info.expressions.items[h.index()].emitted = true;
                }
            },
            .Block(sub) => {
                terminated = try _.validateBlock(allocator, module, func, &sub, resolved, callee_infos, info, cf);
            },
            .If { condition, accept, reject } => {
                const cond_inner = resolved.get(condition).innerWith(&module.types);
                if (cond_inner != .Scalar || cond_inner.scalarKind() != .Bool) {
                    _.last_error = .InvalidIfType(condition);
                    return error.InvalidFunction;
                }
                const branch_cf = ControlFlowCtx{
                    in_loop: cf.in_loop,
                    in_switch: cf.in_switch,
                    in_continuing: cf.in_continuing,
                    in_non_uniform: cf.in_non_uniform || (info.expressions.items[condition.index()].non_uniform_result != null),
                    has_return_value: cf.has_return_value,
                    return_type: cf.return_type,
                };
                const t_accept = try _.validateBlock(allocator, module, func, &accept, resolved, callee_infos, info, branch_cf);
                const t_reject = try _.validateBlock(allocator, module, func, &reject, resolved, callee_infos, info, branch_cf);
                terminated = t_accept && t_reject;
            },
            .Switch { selector, cases } => {
                const sel_inner = resolved.get(selector).innerWith(&module.types);
                if (sel_sc := sel_inner.scalar()) {
                    if (sel_sc.kind != .Sint && sel_sc.kind != .Uint) {
                        _.last_error = .InvalidSwitchType(selector);
                        return error.InvalidFunction;
                    }
                } else {
                    _.last_error = .InvalidSwitchType(selector);
                    return error.InvalidFunction;
                }
                let has_default = false;
                let all_terminate = cases.items.len > 0;
                const sw_cf = ControlFlowCtx{
                    in_loop: cf.in_loop,
                    in_switch: true,
                    in_continuing: cf.in_continuing,
                    in_non_uniform: cf.in_non_uniform || (info.expressions.items[selector.index()].non_uniform_result != null),
                    has_return_value: cf.has_return_value,
                    return_type: cf.return_type,
                };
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
                    const ct = try _.validateBlock(allocator, module, func, &c.body, resolved, callee_infos, info, sw_cf);
                    if (!ct && !c.fall_through) {
                        all_terminate = false;
                    }
                    ci += 1;
                }
                if (!has_default) {
                    _.last_error = .MissingDefaultSwitchCase;
                    return error.InvalidFunction;
                }
                terminated = all_terminate;
            },
            .Loop { body, continuing, break_if } => {
                const body_cf = ControlFlowCtx{
                    in_loop: true,
                    in_switch: cf.in_switch,
                    in_continuing: false,
                    in_non_uniform: cf.in_non_uniform,
                    has_return_value: cf.has_return_value,
                    return_type: cf.return_type,
                };
                * = try _.validateBlock(allocator, module, func, &body, resolved, callee_infos, info, body_cf);

                const cont_cf = ControlFlowCtx{
                    in_loop: true,
                    in_switch: cf.in_switch,
                    in_continuing: true,
                    in_non_uniform: cf.in_non_uniform,
                    has_return_value: cf.has_return_value,
                    return_type: cf.return_type,
                };
                * = try _.validateBlock(allocator, module, func, &continuing, resolved, callee_infos, info, cont_cf);

                if (bif := break_if) {
                    const bif_inner = resolved.get(bif).innerWith(&module.types);
                    if (bif_inner != .Scalar || bif_inner.scalarKind() != .Bool) {
                        _.last_error = .InvalidIfType(bif);
                        return error.InvalidFunction;
                    }
                }
            },
            .Break => {
                if (!cf.in_loop && !cf.in_switch) {
                    _.last_error = .BreakOutsideLoopOrSwitch;
                    return error.InvalidFunction;
                }
                terminated = true;
            },
            .Continue => {
                if (!cf.in_loop || cf.in_continuing) {
                    _.last_error = .ContinueOutsideLoop;
                    return error.InvalidFunction;
                }
                terminated = true;
            },
            .Return { value } => {
                if (cf.in_continuing) {
                    _.last_error = .ReturnInContinuing;
                    return error.InvalidFunction;
                }
                if (val_h := value) {
                    if (ret_ty := cf.return_type) {
                        const val_inner = resolved.get(val_h).innerWith(&module.types);
                        const expected_inner = module.types.get(ret_ty).inner;
                        if (!compareTypes(val_inner, expected_inner, &module.types)) {
                            _.last_error = .InvalidReturnType;
                            return error.InvalidFunction;
                        }
                    } else {
                        _.last_error = .InvalidReturnType;
                        return error.InvalidFunction;
                    }
                } else if (cf.has_return_value) {
                    _.last_error = .InvalidReturnType;
                    return error.InvalidFunction;
                }
                terminated = true;
            },
            .Kill => {
                if (cf.in_continuing) {
                    _.last_error = .KillInContinuing;
                    return error.InvalidFunction;
                }
                info.available_stages = info.available_stages.intersection(ShaderStages.FRAGMENT);
                info.may_kill = true;
                terminated = true;
            },
            .ControlBarrier(barrier) => {
                try _.validateBarrier(barrier, info, cf);
            },
            .MemoryBarrier(barrier) => {
                try _.validateBarrier(barrier, info, cf);
            },
            .Store { pointer, value } => {
                _.markGlobalUseFromPointer(func, pointer, info, GlobalUse.WRITE);
                const ptr_inner = resolved.get(pointer).innerWith(&module.types);
                if (space := ptr_inner.pointerSpace()) {
                    if (!space.isWriteable()) {
                        _.last_error = .InvalidStoreAddressSpace(space);
                        return error.InvalidFunction;
                    }
                } else {
                    _.last_error = .InvalidStorePointer(pointer);
                    return error.InvalidFunction;
                }
                * = value;
            },
            .ImageStore { image } => {
                _.markGlobalUseFromExpr(func, image, info, GlobalUse.WRITE);
            },
            .Atomic { pointer } => {
                _.markGlobalUseFromPointer(func, pointer, info, GlobalUse.ATOMIC);
            },
            .ImageAtomic { image } => {
                _.markGlobalUseFromExpr(func, image, info, GlobalUse.ATOMIC);
            },
            .WorkGroupUniformLoad { pointer } => {
                _.markGlobalUseFromPointer(func, pointer, info, GlobalUse.READ);
                info.available_stages = info.available_stages.intersection(ShaderStages.COMPUTE_LIKE);
                info.uniformity.requirements.insert(UniformityRequirements.WORK_GROUP_BARRIER);
            },
            .Call { function: callee_h, arguments } => {
                if (callee_h.index() >= module.functions.len()) {
                    _.last_error = .InvalidCallTarget(callee_h);
                    return error.InvalidFunction;
                }
                const callee = module.functions.getConstPtr(callee_h);
                if (arguments.items.len != callee.arguments.items.len) {
                    _.last_error = .InvalidCallArgumentCount {
                        expected: callee.arguments.items.len,
                        actual: arguments.items.len,
                    };
                    return error.InvalidFunction;
                }
                if (callee_h.index() < callee_infos.len()) {
                    const ci = callee_infos.getConstPtr(callee_h);
                    info.available_stages = info.available_stages.intersection(ci.available_stages);
                    info.uniformity.requirements.insert(ci.uniformity.requirements);
                    if (ci.may_kill) info.may_kill = true;
                    let g: usize = 0;
                    while (g < info.global_uses.items.len && g < ci.global_uses.items.len) {
                        info.global_uses.items[g].insert(ci.global_uses.items[g]);
                        g += 1;
                    }
                    for (pair of ci.sampling_set.items) {
                        try info.addSamplingPair(allocator, pair);
                    }
                }
            },
            .SubgroupBallot | .SubgroupGather | .SubgroupCollectiveOperation | .SubgroupBallotFindBit => {
                if (!_.capabilities.contains(Capabilities.SUBGROUP)) {
                    _.last_error = .MissingCapability(Capabilities.SUBGROUP);
                    return error.InvalidFunction;
                }
                info.uniformity.requirements.insert(UniformityRequirements.SUBGROUP_OPERATION);
            },
            else => {},
        }
        return terminated;
    }

    fn validateBarrier(*_, barrier: Barrier, info: *FunctionInfo, cf: ControlFlowCtx): void! {
        if (barrier.contains(Barrier.SUB_GROUP)) {
            if (!_.capabilities.contains(Capabilities.SUBGROUP_BARRIER)) {
                _.last_error = .MissingCapability(Capabilities.SUBGROUP_BARRIER);
                return error.InvalidFunction;
            }
            info.uniformity.requirements.insert(UniformityRequirements.SUBGROUP_BARRIER);
        } else {
            info.available_stages = info.available_stages.intersection(ShaderStages.COMPUTE_LIKE);
            info.uniformity.requirements.insert(UniformityRequirements.WORK_GROUP_BARRIER);
        }
        if (_.flags.contains(ValidationFlags.CONTROL_FLOW_UNIFORMITY) && cf.in_non_uniform) {
            _.last_error = .NonUniformControlFlow(UniformityRequirements.WORK_GROUP_BARRIER);
            return error.InvalidFunction;
        }
    }

    fn addRef(info: *FunctionInfo, sub: Handle(Expression), current: *ExpressionInfo) {
        const idx = sub.index();
        if (idx < info.expressions.items.len) {
            info.expressions.items[idx].ref_count += 1;
            if (current.non_uniform_result == null) {
                current.non_uniform_result = info.expressions.items[idx].non_uniform_result;
            }
        }
    }

    fn rootGlobal(func: *const Function, expr_h: Handle(Expression)): Handle(GlobalVariable)? {
        let cur = expr_h;
        let depth: usize = 0;
        while (depth < 64) {
            switch (func.expressions.get(cur)) {
                .GlobalVariable(gh) => return gh,
                .Access { base } => cur = base,
                .AccessIndex { base } => cur = base,
                else => return null,
            }
            depth += 1;
        }
        return null;
    }

    fn markGlobalUseFromPointer(func: *const Function, ptr: Handle(Expression), info: *FunctionInfo, use: GlobalUse) {
        if (gh := _.rootGlobal(func, ptr)) {
            if (gh.index() < info.global_uses.items.len) {
                info.global_uses.items[gh.index()].insert(use);
            }
        }
    }

    fn markGlobalUseFromExpr(func: *const Function, expr_h: Handle(Expression), info: *FunctionInfo, use: GlobalUse) {
        _.markGlobalUseFromPointer(func, expr_h, info, use);
    }
}
