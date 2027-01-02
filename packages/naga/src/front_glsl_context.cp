// GLSL Frontend lowering context, type resolution, implicit conversions, swizzling,
// and GLSL type/format utilities.
// Ported from `naga-31.0.1/src/front/glsl/{context,types}.rs`.

const std = @import("std");
import { ManagedVec } from "cap:col";
import { Span } from "./span.cp";
import { Handle, Arena, UniqueArena } from "./arena.cp";
import {
    Type,
    TypeInner,
    Scalar,
    ScalarKind,
    VectorSize,
    AddressSpace,
    StorageAccess,
    StorageFormat,
    ImageDimension,
    ImageClass,
    ArraySize,
} from "./ir_types.cp";
import {
    Expression,
    LocalVariable,
    Literal,
    SwizzleComponent,
    BinaryOperator,
} from "./ir_expr.cp";
import { Module, Function, Block, Statement } from "./ir_stmt.cp";
import { Emitter } from "./proc_emitter.cp";
import { ResolveContext, TypeResolution } from "./proc_typifier.cp";
import { SymbolTable, FrontTypifier } from "./front_common.cp";
import { GlslTypeToken, Integer, Float } from "./front_glsl_lexer.cp";
import { GlslError, GlslErrorKind } from "./front_glsl_error.cp";
import { HirExpr, VariableReference, ProgramMeta } from "./front_glsl_ast.cp";

/// Statement-scoped arena for HIR expressions parsed within a single statement.
/// Mirrors `naga::front::glsl::context::StmtContext`.
pub struct StmtContext {
    hir_exprs: Arena(HirExpr) = Arena(HirExpr).init(),

    static fn init(): StmtContext {
        return StmtContext{
            hir_exprs: Arena(HirExpr).init(),
        };
    }

    fn deinit(*_, allocator: std.mem.Allocator) {
        for (*e of _.hir_exprs.sliceMut()) {
            e.deinit(allocator);
        }
        _.hir_exprs.deinit(allocator);
    }

    fn append(*_, allocator: std.mem.Allocator, expr: HirExpr): Handle(HirExpr)! {
        return _.hir_exprs.append(allocator, expr, expr.meta);
    }

    fn get(handle: Handle(HirExpr)): HirExpr {
        return _.hir_exprs.get(handle);
    }

    fn getConstPtr(handle: Handle(HirExpr)): *const HirExpr {
        return _.hir_exprs.getConstPtr(handle);
    }
}

/// Position of an expression being lowered (LHS target, RHS value, or access base).
pub enum ExprPos {
    /// Expression is on the left-hand side of an assignment or `out`/`inout` parameter.
    Lhs,
    /// Expression is on the right-hand side (value position).
    Rhs,
    /// Expression is the base of an indexing or member access expression.
    AccessBase: {
        constant_index: bool,
    },
}

/// Result of lowering a single HIR expression to Naga IR.
pub struct LoweredExpr {
    handle: Handle(Expression),
    is_pointer: bool = false,
    mutable: bool = false,
    sampler: Handle(Expression)? = null,
}

/// Associates a combined GLSL sampler expression with its underlying Naga sampler handle.
pub struct SamplerBindingPair {
    image_expr: Handle(Expression),
    sampler_expr: Handle(Expression),
}

/// Parsed GLSL vector swizzle (e.g. `.xy`, `.rgb`, `.stp`).
pub struct ParsedSwizzle {
    components: [4]SwizzleComponent,
    len: u8,
    has_duplicates: bool,
    max_index: u8,

    fn vectorSize(): VectorSize? {
        return VectorSize.fromU32(u32(_.len));
    }

    fn isValidFor(vec_size: VectorSize): bool {
        return u32(_.max_index) < vec_size.asU32();
    }
}

/// Result of harmonizing two binary operands (with implicit promotion & splatting).
pub struct BinaryOperands {
    left: Handle(Expression),
    right: Handle(Expression),
    left_inner: TypeInner,
    right_inner: TypeInner,
}

/// Per-function lowering context for the GLSL frontend.
/// Mirrors `naga::front::glsl::context::Context`.
pub struct GlslContext {
    module: *Module,
    function: *Function,
    emitter: Emitter = Emitter.init(),
    typifier: FrontTypifier = FrontTypifier.init(),
    symbol_table: SymbolTable(VariableReference) = SymbolTable(VariableReference).init(),
    samplers: ManagedVec<SamplerBindingPair> = ManagedVec<SamplerBindingPair>.init(std.heap.page_allocator),
    errors: *ManagedVec<GlslError>,
    meta: *const ProgramMeta,
    is_const_context: bool = false,

    static fn init(
        module: *Module,
        function: *Function,
        errors: *ManagedVec<GlslError>,
        meta: *const ProgramMeta,
    ): GlslContext {
        let ctx = GlslContext{
            module: module,
            function: function,
            emitter: Emitter.init(),
            typifier: FrontTypifier.init(),
            symbol_table: SymbolTable(VariableReference).init(),
            samplers: ManagedVec<SamplerBindingPair>.init(std.heap.page_allocator),
            errors: errors,
            meta: meta,
            is_const_context: false,
        };
        ctx.emitter.start(&function.expressions);
        return ctx;
    }

    fn deinit(*_, allocator: std.mem.Allocator) {
        _.typifier.deinit(allocator);
        _.symbol_table.deinit(allocator);
        _.samplers.deinit();
    }

    /// Starts the expression emitter if it is not currently running.
    fn emitStart(*_) {
        if (!_.emitter.isRunning()) {
            _.emitter.start(&_.function.expressions);
        }
    }

    /// Flushes any pending emitted expressions into `body` and restarts the emitter.
    fn emitRestart(*_, allocator: std.mem.Allocator, body: *Block, span: Span): void! {
        try _.emitter.finishInto(allocator, &_.function.expressions, body, span);
        _.emitter.start(&_.function.expressions);
    }

    /// Flushes any pending emitted expressions into `body` without restarting.
    fn emitFlush(*_, allocator: std.mem.Allocator, body: *Block, span: Span): void! {
        try _.emitter.finishInto(allocator, &_.function.expressions, body, span);
    }

    /// Appends an `Expression` to the current function's expression arena.
    /// Pre-emit expressions (`Literal`, `Constant`, `LocalVariable`, etc.) flush and restart
    /// the active `Emitter` range so Naga IR validation invariants are preserved.
    fn addExpression(
        *_,
        allocator: std.mem.Allocator,
        expr: Expression,
        span: Span,
        body: *Block,
    ): Handle(Expression)! {
        const needs_pre_emit = expr.needsPreEmit();
        if (needs_pre_emit) {
            try _.emitter.finishInto(allocator, &_.function.expressions, body, span);
        }
        const handle = try _.function.expressions.append(allocator, expr, span);
        if (needs_pre_emit) {
            _.emitter.start(&_.function.expressions);
        }
        return handle;
    }

    /// Appends a literal expression directly.
    fn addLiteral(
        *_,
        allocator: std.mem.Allocator,
        lit: Literal,
        span: Span,
        body: *Block,
    ): Handle(Expression)! {
        return _.addExpression(allocator, .Literal(lit), span, body);
    }

    /// Declares a new local variable in the current function and returns its pointer expression handle.
    fn addLocalVar(
        *_,
        allocator: std.mem.Allocator,
        name: string?,
        ty: Handle(Type),
        init_expr: Handle(Expression)?,
        span: Span,
        body: *Block,
    ): Handle(Expression)! {
        const lv_handle = try _.function.local_variables.append(
            allocator,
            LocalVariable{
                name: name,
                ty: ty,
                init: init_expr,
            },
            span,
        );
        return _.addExpression(allocator, .LocalVariable(lv_handle), span, body);
    }

    /// Resolves and caches the `TypeResolution` of `expr`.
    fn resolveType(
        *_,
        allocator: std.mem.Allocator,
        expr: Handle(Expression),
        span: Span,
    ): TypeResolution! {
        const rctx = ResolveContext.withLocals(
            _.module,
            &_.function.local_variables,
            _.function.arguments.items,
        );
        _.typifier.grow(allocator, expr, &_.function.expressions, &rctx) catch {
            try _.errors.push(GlslError.semantic("Failed to resolve expression type", span));
            return .Value(.Scalar(Scalar.F32));
        };
        return _.typifier.get(expr);
    }

    /// Resolves and returns the `TypeInner` of `expr`.
    fn resolveTypeInner(
        *_,
        allocator: std.mem.Allocator,
        expr: Handle(Expression),
        span: Span,
    ): TypeInner! {
        const res = try _.resolveType(allocator, expr, span);
        return res.innerWith(&_.module.types);
    }

    /// Resolves the type of `expr` and ensures it is interned in `module.types`.
    fn resolveTypeHandle(
        *_,
        allocator: std.mem.Allocator,
        expr: Handle(Expression),
        span: Span,
    ): Handle(Type)! {
        const res = try _.resolveType(allocator, expr, span);
        return switch (res) {
            .Handle(h) => h,
            .Value(inner) => try _.module.types.insert(allocator, Type.unnamed(inner), span),
        };
    }

    /// Pushes a new lexical variable scope.
    fn pushScope(*_, allocator: std.mem.Allocator): void! {
        try _.symbol_table.pushScope(allocator);
    }

    /// Pops the innermost lexical variable scope.
    fn popScope(*_) {
        _.symbol_table.popScope();
    }

    /// Registers a variable in the current lexical scope.
    fn addVar(*_, allocator: std.mem.Allocator, name: string, var_ref: VariableReference): VariableReference?! {
        return _.symbol_table.add(allocator, name, var_ref);
    }

    /// Looks up a local variable in the lexical symbol table.
    fn lookupLocalVar(name: string): VariableReference? {
        return _.symbol_table.lookup(name);
    }

    /// Registers a combined image-sampler association for `sampler2D(tex, samp)` lowering.
    fn registerSamplerPair(
        *_,
        allocator: std.mem.Allocator,
        image_expr: Handle(Expression),
        sampler_expr: Handle(Expression),
    ): void! {
        for (*pair of _.samplers.items) {
            if (pair.image_expr.eql(image_expr)) {
                pair.sampler_expr = sampler_expr;
                return;
            }
        }
        if (_.samplers.capacity() == 0) {
            _.samplers.alloc = allocator;
        }
        try _.samplers.push(SamplerBindingPair{
            image_expr: image_expr,
            sampler_expr: sampler_expr,
        });
    }

    /// Finds the associated sampler expression for a combined image expression.
    fn findSamplerFor(image_expr: Handle(Expression)): Handle(Expression)? {
        for (pair of _.samplers.items) {
            if (pair.image_expr.eql(image_expr)) {
                return pair.sampler_expr;
            }
        }
        return null;
    }

    /// Emits a `Load` expression if `expr` has a pointer type (`Pointer` or `ValuePointer`).
    fn loadIfPointer(
        *_,
        allocator: std.mem.Allocator,
        expr: Handle(Expression),
        span: Span,
        body: *Block,
    ): Handle(Expression)! {
        const inner = try _.resolveTypeInner(allocator, expr, span);
        if (isPointerType(inner)) {
            return _.addExpression(allocator, .Load { pointer: expr }, span, body);
        }
        return expr;
    }

    /// Implicitly converts `expr` to `target_scalar` if allowed by GLSL implicit conversion rules.
    fn implicitConversion(
        *_,
        allocator: std.mem.Allocator,
        expr: Handle(Expression),
        span: Span,
        target_scalar: Scalar,
        body: *Block,
    ): Handle(Expression)! {
        const inner = try _.resolveTypeInner(allocator, expr, span);
        if (src_scalar := inner.scalar()) {
            if (src_scalar.eql(target_scalar)) {
                return expr;
            }
            if (canImplicitlyConvert(src_scalar, target_scalar)) {
                return _.addExpression(allocator, .As {
                    expr: expr,
                    target: target_scalar,
                }, span, body);
            }
        }
        return expr;
    }

    /// Explicitly converts `expr` to `target_scalar` using `Expression.As`.
    fn explicitConversion(
        *_,
        allocator: std.mem.Allocator,
        expr: Handle(Expression),
        span: Span,
        target_scalar: Scalar,
        body: *Block,
    ): Handle(Expression)! {
        const inner = try _.resolveTypeInner(allocator, expr, span);
        if (src_scalar := inner.scalar()) {
            if (src_scalar.eql(target_scalar)) {
                return expr;
            }
        }
        return _.addExpression(allocator, .As {
            expr: expr,
            target: target_scalar,
        }, span, body);
    }

    /// Emits an `Expression.Splat` to broadcast scalar `expr` to a vector of `size`.
    fn splat(
        *_,
        allocator: std.mem.Allocator,
        expr: Handle(Expression),
        size: VectorSize,
        span: Span,
        body: *Block,
    ): Handle(Expression)! {
        return _.addExpression(allocator, .Splat {
            size: size,
            value: expr,
        }, span, body);
    }

    /// Resizes a vector expression to `target_size` via swizzle (shrinking) or zero-padded compose.
    fn vectorResize(
        *_,
        allocator: std.mem.Allocator,
        target_size: VectorSize,
        expr: Handle(Expression),
        span: Span,
        body: *Block,
    ): Handle(Expression)! {
        const inner = try _.resolveTypeInner(allocator, expr, span);
        let result: Handle(Expression) = expr;
        switch (inner) {
            .Scalar => {
                result = try _.splat(allocator, expr, target_size, span, body);
            },
            .Vector { size: src_size, scalar } => {
                if (src_size == target_size) {
                    result = expr;
                } else if (target_size.asU32() < src_size.asU32()) {
                    result = try _.addExpression(allocator, .Swizzle {
                        size: target_size,
                        vector: expr,
                        pattern: SwizzleComponent.XYZW,
                    }, span, body);
                } else {
                    // Growing vector: pad with scalar zero
                    const zero_lit = Literal.zero(scalar) ?? .F32(0.0);
                    const zero_expr = try _.addLiteral(allocator, zero_lit, span, body);
                    const needed = target_size.asUsize() - src_size.asUsize();
                    let comps = try unsafe { allocator.alloc(Handle(Expression), 1 + needed) };
                    comps[0] = expr;
                    let k: usize = 0;
                    while (k < needed) {
                        comps[1 + k] = zero_expr;
                        k += 1;
                    }
                    const target_ty = try _.module.types.insert(
                        allocator,
                        Type.unnamed(.Vector { size: target_size, scalar: scalar }),
                        span,
                    );
                    result = try _.addExpression(allocator, .Compose {
                        ty: target_ty,
                        components: comps,
                    }, span, body);
                }
            },
            else => {
                result = expr;
            },
        }
        return result;
    }

    /// Harmonizes binary operands: performs implicit scalar promotion (`int -> uint -> float -> double`)
    /// and scalar-to-vector splatting where appropriate for the operator.
    fn harmonizeBinaryOperands(
        *_,
        allocator: std.mem.Allocator,
        op: BinaryOperator,
        left_in: Handle(Expression),
        left_span: Span,
        right_in: Handle(Expression),
        right_span: Span,
        body: *Block,
    ): BinaryOperands! {
        let left = left_in;
        let right = right_in;
        let left_inner = try _.resolveTypeInner(allocator, left, left_span);
        let right_inner = try _.resolveTypeInner(allocator, right, right_span);

        // Shift operators: right operand must be unsigned in Naga IR (`u32`)
        if (op == .ShiftLeft || op == .ShiftRight) {
            if (rs := right_inner.scalar()) {
                if (rs.kind == .Sint) {
                    right = try _.explicitConversion(allocator, right, right_span, Scalar.U32, body);
                    right_inner = try _.resolveTypeInner(allocator, right, right_span);
                }
            }
            // Splat scalar shift amount if left is a vector
            switch (left_inner) {
                .Vector { size } => {
                    if (right_inner == .Scalar) {
                        right = try _.splat(allocator, right, size, right_span, body);
                        right_inner = try _.resolveTypeInner(allocator, right, right_span);
                    }
                },
                else => {},
            }
            return BinaryOperands{
                left: left,
                right: right,
                left_inner: left_inner,
                right_inner: right_inner,
            };
        }

        // Scalar promotion if scalar types differ
        if (ls := left_inner.scalar()) {
            if (rs := right_inner.scalar()) {
                if (!ls.eql(rs)) {
                    if (canImplicitlyConvert(ls, rs)) {
                        left = try _.implicitConversion(allocator, left, left_span, rs, body);
                        left_inner = try _.resolveTypeInner(allocator, left, left_span);
                    } else if (canImplicitlyConvert(rs, ls)) {
                        right = try _.implicitConversion(allocator, right, right_span, ls, body);
                        right_inner = try _.resolveTypeInner(allocator, right, right_span);
                    }
                }
            }
        }

        // Splat scalar to match vector operand for arithmetic/bitwise/comparison ops
        // (Naga IR supports vec * scalar and scalar * vec for Multiply, but Add/Sub/Div/Mod/Bitwise/Comparison need matching vector sizes)
        const needs_splat = (op != .Multiply);
        if (needs_splat) {
            switch (left_inner) {
                .Vector { size } => {
                    if (right_inner == .Scalar) {
                        right = try _.splat(allocator, right, size, right_span, body);
                        right_inner = try _.resolveTypeInner(allocator, right, right_span);
                    }
                },
                .Scalar => {
                    switch (right_inner) {
                        .Vector { size } => {
                            left = try _.splat(allocator, left, size, left_span, body);
                            left_inner = try _.resolveTypeInner(allocator, left, left_span);
                        },
                        else => {},
                    }
                },
                else => {},
            }
        }

        return BinaryOperands{
            left: left,
            right: right,
            left_inner: left_inner,
            right_inner: right_inner,
        };
    }

    /// Lowers a parsed swizzle on a vector expression.
    fn lowerSwizzle(
        *_,
        allocator: std.mem.Allocator,
        base: Handle(Expression),
        vec_size: VectorSize,
        swizzle: ParsedSwizzle,
        span: Span,
        body: *Block,
    ): Handle(Expression)! {
        if (!swizzle.isValidFor(vec_size)) {
            * = allocator;
            try _.errors.push(GlslError.semantic("Swizzle component out of bounds for vector size", span));
            return base;
        }
        if (swizzle.len == 1) {
            return _.addExpression(allocator, .AccessIndex {
                base: base,
                index: u32(swizzle.components[0].index()),
            }, span, body);
        }
        const out_size = swizzle.vectorSize() ?? .Bi;
        return _.addExpression(allocator, .Swizzle {
            size: out_size,
            vector: base,
            pattern: swizzle.components,
        }, span, body);
    }

    /// Interns a `TypeInner` into `module.types` and returns its handle.
    fn internType(*_, allocator: std.mem.Allocator, inner: TypeInner, span: Span): Handle(Type)! {
        return _.module.types.insert(allocator, Type.unnamed(inner), span);
    }

    /// Interns a scalar type into `module.types`.
    fn internScalar(*_, allocator: std.mem.Allocator, scalar: Scalar, span: Span): Handle(Type)! {
        return _.internType(allocator, .Scalar(scalar), span);
    }

    /// Interns a vector type into `module.types`.
    fn internVector(*_, allocator: std.mem.Allocator, size: VectorSize, scalar: Scalar, span: Span): Handle(Type)! {
        return _.internType(allocator, .Vector { size: size, scalar: scalar }, span);
    }

    /// Interns a matrix type into `module.types`.
    fn internMatrix(
        *_,
        allocator: std.mem.Allocator,
        columns: VectorSize,
        rows: VectorSize,
        scalar: Scalar,
        span: Span,
    ): Handle(Type)! {
        return _.internType(allocator, .Matrix { columns: columns, rows: rows, scalar: scalar }, span);
    }
}

// ============================================================================
// Pure Type Conversion, Swizzle & GLSL Format Helpers (`front/glsl/types.rs`)
// ============================================================================

/// Returns true if `ty` is a `Pointer` or `ValuePointer`.
pub fn isPointerType(ty: TypeInner): bool {
    return switch (ty) {
        .Pointer | .ValuePointer => true,
        else => false,
    };
}

/// Returns the pointee `TypeInner` if `ty` is a pointer, otherwise returns `ty` unchanged.
pub fn derefTypeInner(ty: TypeInner, types: *const UniqueArena(Type)): TypeInner {
    return switch (ty) {
        .Pointer { base } => types.get(base).inner,
        .ValuePointer { size, scalar } => if (vs := size) .Vector { size: vs, scalar: scalar } else .Scalar(scalar),
        else => ty,
    };
}

/// GLSL 450 implicit scalar conversion rules:
/// `int -> uint`, `int -> float`, `int -> double`, `uint -> float`, `uint -> double`, `float -> double`.
pub fn canImplicitlyConvert(src: Scalar, dst: Scalar): bool {
    if (src.eql(dst)) {
        return true;
    }
    return switch (src.kind) {
        .Sint => switch (dst.kind) {
            .Uint => dst.width >= src.width,
            .Float => dst.width >= src.width,
            .Sint => dst.width > src.width,
            else => false,
        },
        .Uint => switch (dst.kind) {
            .Float => dst.width >= src.width,
            .Uint => dst.width > src.width,
            else => false,
        },
        .Float => dst.kind == .Float && dst.width > src.width,
        else => false,
    };
}

/// Computes GLSL overload resolution conversion rank between argument type `src` and parameter type `dst`.
/// Returns `0` for exact match, `1` for `int -> uint/float`, `2` for `float -> double`, or `null` if incompatible.
pub fn implicitConversionRank(src: TypeInner, dst: TypeInner, types: *const UniqueArena(Type)): u32? {
    if (src.nonStructEquivalent(dst, types)) {
        return 0;
    }
    return switch (src) {
        .Scalar(fs) => switch (dst) {
            .Scalar(ts) => scalarConversionRank(fs, ts),
            else => null,
        },
        .Vector { size: fsz, scalar: fs } => switch (dst) {
            .Vector { size: tsz, scalar: ts } => if (fsz == tsz) scalarConversionRank(fs, ts) else null,
            else => null,
        },
        .Matrix { columns: fc, rows: fr, scalar: fs } => switch (dst) {
            .Matrix { columns: tc, rows: tr, scalar: ts } => if (fc == tc && fr == tr) scalarConversionRank(fs, ts) else null,
            else => null,
        },
        else => null,
    };
}

fn scalarConversionRank(src: Scalar, dst: Scalar): u32? {
    if (src.eql(dst)) return 0;
    if (!canImplicitlyConvert(src, dst)) return null;
    if (dst.kind == .Float && dst.width == 8) return 2;
    return 1;
}

/// Parses a GLSL swizzle identifier (e.g. `"xyzw"`, `"rgba"`, `"stpq"`).
/// Returns `null` if invalid, empty, > 4 chars, or mixes component sets.
pub fn parseSwizzle(field: string): ParsedSwizzle? {
    if (field.len == 0 || field.len > 4) {
        return null;
    }
    // Set 0 = xyzw, Set 1 = rgba, Set 2 = stpq
    let set_id: u8 = 255;
    let comps: [4]SwizzleComponent = [ .X, .Y, .Z, .W ];
    let seen_mask: u8 = 0;
    let has_dups = false;
    let max_idx: u8 = 0;

    let i: usize = 0;
    while (i < field.len) {
        const ch = field[i];
        let cur_set: u8 = 0;
        let comp: SwizzleComponent = .X;
        switch (ch) {
            'x' => { cur_set = 0; comp = .X; },
            'y' => { cur_set = 0; comp = .Y; },
            'z' => { cur_set = 0; comp = .Z; },
            'w' => { cur_set = 0; comp = .W; },
            'r' => { cur_set = 1; comp = .X; },
            'g' => { cur_set = 1; comp = .Y; },
            'b' => { cur_set = 1; comp = .Z; },
            'a' => { cur_set = 1; comp = .W; },
            's' => { cur_set = 2; comp = .X; },
            't' => { cur_set = 2; comp = .Y; },
            'p' => { cur_set = 2; comp = .Z; },
            'q' => { cur_set = 2; comp = .W; },
            else => return null,
        }
        if (set_id == 255) {
            set_id = cur_set;
        } else if (set_id != cur_set) {
            return null;
        }
        const idx = u8(comp.index());
        const bit: u8 = u8(1) << u3(idx);
        if ((seen_mask & bit) != 0) {
            has_dups = true;
        }
        seen_mask |= bit;
        if (idx > max_idx) {
            max_idx = idx;
        }
        comps[i] = comp;
        i += 1;
    }

    return ParsedSwizzle{
        components: comps,
        len: u8(field.len),
        has_duplicates: has_dups,
        max_index: max_idx,
    };
}

/// Converts a `GlslTypeToken` to its Naga `TypeInner` (returns `null` for `void`).
pub fn glslTypeTokenToInner(tok: GlslTypeToken): TypeInner? {
    return switch (tok) {
        .Void => null,
        .Scalar(s) => .Scalar(s),
        .Vector { size, scalar } => .Vector { size: size, scalar: scalar },
        .Matrix { columns, rows, scalar } => .Matrix { columns: columns, rows: rows, scalar: scalar },
        .Sampler { comparison } => .Sampler { comparison: comparison },
        .Image { dim, arrayed, class: img_class } => .Image { dim: dim, arrayed: arrayed, class: img_class },
        .CombinedSampler { dim, arrayed, multi, shadow, kind } => .Image {
            dim: dim,
            arrayed: arrayed,
            class: if (shadow) .Depth { multi: multi } else .Sampled { kind: kind, multi: multi },
        },
        .SubpassInput { multi, kind } => .Image {
            dim: .D2,
            arrayed: false,
            class: .Sampled { kind: kind, multi: multi },
        },
        .AtomicUint => .Atomic(Scalar.U32),
    };
}

/// Interns a `GlslTypeToken` into `types`, returning `null` for `void`.
pub fn internGlslTypeToken(
    allocator: std.mem.Allocator,
    types: *UniqueArena(Type),
    tok: GlslTypeToken,
    span: Span,
): Handle(Type)?! {
    if (inner := glslTypeTokenToInner(tok)) {
        return try types.insert(allocator, Type.unnamed(inner), span);
    }
    return null;
}

/// Converts a GLSL lexer `Integer` token into a Naga `Literal`.
pub fn glslIntToLiteral(lit: Integer): Literal {
    if (lit.signed) {
        if (lit.width == 64) {
            return .I64(@bitCast(lit.value));
        }
        const truncated: u32 = u32(lit.value & 0xFFFF_FFFF);
        return .I32(@bitCast(truncated));
    } else {
        if (lit.width == 64) {
            return .U64(lit.value);
        }
        return .U32(u32(lit.value & 0xFFFF_FFFF));
    }
}

/// Converts a GLSL lexer `Float` token into a Naga `Literal`.
pub fn glslFloatToLiteral(lit: Float): Literal {
    if (lit.width == 64) {
        return .F64(lit.value);
    }
    if (lit.width == 16) {
        return .F16(@floatCast(lit.value));
    }
    return .F32(@floatCast(lit.value));
}

/// Maps a GLSL `layout(...)` image format qualifier string to `StorageFormat`.
/// Mirrors `naga::front::glsl::types::parse_format`.
pub fn parseStorageFormatQualifier(name: string): StorageFormat? {
    // 32-bit float
    if (std.mem.eql(u8, name, "rgba32f")) return .Rgba32Float;
    if (std.mem.eql(u8, name, "rg32f")) return .Rg32Float;
    if (std.mem.eql(u8, name, "r32f")) return .R32Float;
    // 16-bit float
    if (std.mem.eql(u8, name, "rgba16f")) return .Rgba16Float;
    if (std.mem.eql(u8, name, "rg16f")) return .Rg16Float;
    if (std.mem.eql(u8, name, "r16f")) return .R16Float;
    // Packed float / unorm / uint
    if (std.mem.eql(u8, name, "r11f_g11f_b10f")) return .Rg11b10Ufloat;
    if (std.mem.eql(u8, name, "rgb10_a2")) return .Rgb10a2Unorm;
    if (std.mem.eql(u8, name, "rgb10_a2ui")) return .Rgb10a2Uint;
    // 16-bit unorm / snorm
    if (std.mem.eql(u8, name, "rgba16")) return .Rgba16Unorm;
    if (std.mem.eql(u8, name, "rg16")) return .Rg16Unorm;
    if (std.mem.eql(u8, name, "r16")) return .R16Unorm;
    if (std.mem.eql(u8, name, "rgba16_snorm")) return .Rgba16Snorm;
    if (std.mem.eql(u8, name, "rg16_snorm")) return .Rg16Snorm;
    if (std.mem.eql(u8, name, "r16_snorm")) return .R16Snorm;
    // 8-bit unorm / snorm
    if (std.mem.eql(u8, name, "rgba8")) return .Rgba8Unorm;
    if (std.mem.eql(u8, name, "rg8")) return .Rg8Unorm;
    if (std.mem.eql(u8, name, "r8")) return .R8Unorm;
    if (std.mem.eql(u8, name, "rgba8_snorm")) return .Rgba8Snorm;
    if (std.mem.eql(u8, name, "rg8_snorm")) return .Rg8Snorm;
    if (std.mem.eql(u8, name, "r8_snorm")) return .R8Snorm;
    // Signed integer
    if (std.mem.eql(u8, name, "rgba32i")) return .Rgba32Sint;
    if (std.mem.eql(u8, name, "rgba16i")) return .Rgba16Sint;
    if (std.mem.eql(u8, name, "rgba8i")) return .Rgba8Sint;
    if (std.mem.eql(u8, name, "rg32i")) return .Rg32Sint;
    if (std.mem.eql(u8, name, "rg16i")) return .Rg16Sint;
    if (std.mem.eql(u8, name, "rg8i")) return .Rg8Sint;
    if (std.mem.eql(u8, name, "r32i")) return .R32Sint;
    if (std.mem.eql(u8, name, "r16i")) return .R16Sint;
    if (std.mem.eql(u8, name, "r8i")) return .R8Sint;
    // Unsigned integer
    if (std.mem.eql(u8, name, "rgba32ui")) return .Rgba32Uint;
    if (std.mem.eql(u8, name, "rgba16ui")) return .Rgba16Uint;
    if (std.mem.eql(u8, name, "rgba8ui")) return .Rgba8Uint;
    if (std.mem.eql(u8, name, "rg32ui")) return .Rg32Uint;
    if (std.mem.eql(u8, name, "rg16ui")) return .Rg16Uint;
    if (std.mem.eql(u8, name, "rg8ui")) return .Rg8Uint;
    if (std.mem.eql(u8, name, "r32ui")) return .R32Uint;
    if (std.mem.eql(u8, name, "r16ui")) return .R16Uint;
    if (std.mem.eql(u8, name, "r8ui")) return .R8Uint;
    if (std.mem.eql(u8, name, "r64ui")) return .R64Uint;
    return null;
}

/// Returns the number of scalar components in a scalar, vector, or matrix `TypeInner`.
pub fn scalarComponentCount(inner: TypeInner): usize {
    return switch (inner) {
        .Scalar => 1,
        .Vector { size } => size.asUsize(),
        .Matrix { columns, rows } => columns.asUsize() * rows.asUsize(),
        else => 0,
    };
}
