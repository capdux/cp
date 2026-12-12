// Constant and override expression evaluation & folding engine.
// Ported from `naga-31.0.1/src/proc/constant_evaluator.rs`.

const std = @import("std");
import { Span } from "./span.cp";
import { Handle, Arena, UniqueArena, HandleVec } from "./arena.cp";
import {
    Type,
    TypeInner,
    Scalar,
    ScalarKind,
    VectorSize,
    ArraySize,
} from "./ir_types.cp";
import {
    Expression,
    Literal,
    Constant,
    Override,
    UnaryOperator,
    BinaryOperator,
    MathFunction,
    RelationalFunction,
    SwizzleComponent,
} from "./ir_expr.cp";
import { Module, Function } from "./ir_stmt.cp";
import { Layouter } from "./proc_layouter.cp";
import {
    evalUnaryLiteral,
    evalBinaryLiteral,
    evalAsLiteral,
    evalBitcastLiteral,
    evalMathUnary,
    evalMathBinary,
    evalMathTernary,
    evalRelational,
} from "./proc_const_eval_ops.cp";

/// Evaluation-time classification of an expression.
/// Mirrors `naga::proc::ExpressionKind`.
pub enum ExpressionKind: u8 {
    /// Evaluable at shader-creation time (WGSL `const-expression`).
    Const = 0,
    /// Evaluable at pipeline-creation time (WGSL `override-expression`).
    Override = 1,
    /// Evaluable only at shader execution time (WGSL `runtime-expression`).
    Runtime = 2,
}

/// Tracks the `ExpressionKind` (`Const` / `Override` / `Runtime`) for every expression in an arena.
/// Mirrors `naga::proc::ExpressionKindTracker`.
pub struct ExpressionKindTracker {
    kinds: HandleVec(Expression, ExpressionKind) = HandleVec(Expression, ExpressionKind).init(),

    static fn init(): ExpressionKindTracker {
        return ExpressionKindTracker{
            kinds: HandleVec(Expression, ExpressionKind).init(),
        };
    }

    fn deinit(*_, allocator: std.mem.Allocator) {
        _.kinds.deinit(allocator);
    }

    fn clear(*_) {
        _.kinds.clear();
    }

    fn isConst(handle: Handle(Expression)): bool {
        if (k := _.kinds.tryGet(handle)) {
            return k.* == .Const;
        }
        return false;
    }

    fn isConstOrOverride(handle: Handle(Expression)): bool {
        if (k := _.kinds.tryGet(handle)) {
            return k.* == .Const || k.* == .Override;
        }
        return false;
    }

    fn insert(*_, allocator: std.mem.Allocator, handle: Handle(Expression), expr: Expression): void! {
        const k = _.classify(expr);
        try _.kinds.insert(allocator, handle, k);
    }

    fn classify(expr: Expression): ExpressionKind {
        return switch (expr) {
            .Literal | .Constant | .ZeroValue => .Const,
            .Override => .Override,
            .Compose { components } => blk: {
                let kind = ExpressionKind.Const;
                for (c of components) {
                    const ck = _.kindOf(c);
                    if (ck == .Runtime) break :blk .Runtime;
                    if (ck == .Override) kind = .Override;
                }
                break :blk kind;
            },
            .Splat { value } => _.kindOf(value),
            .Swizzle { vector } => _.kindOf(vector),
            .AccessIndex { base } => _.kindOf(base),
            .Access { base, index } => combineKind(_.kindOf(base), _.kindOf(index)),
            .Unary { expr: sub } => _.kindOf(sub),
            .Binary { left, right } => combineKind(_.kindOf(left), _.kindOf(right)),
            .Select { condition, accept, reject } => combineKind(
                _.kindOf(condition),
                combineKind(_.kindOf(accept), _.kindOf(reject)),
            ),
            .As { expr: sub } => _.kindOf(sub),
            .Bitcast { expr: sub } => _.kindOf(sub),
            .Relational { argument } => _.kindOf(argument),
            .Math { arg, arg1, arg2, arg3 } => blk: {
                let k = _.kindOf(arg);
                if (a1 := arg1) k = combineKind(k, _.kindOf(a1));
                if (a2 := arg2) k = combineKind(k, _.kindOf(a2));
                if (a3 := arg3) k = combineKind(k, _.kindOf(a3));
                break :blk k;
            },
            else => .Runtime,
        };
    }

    fn kindOf(handle: Handle(Expression)): ExpressionKind {
        if (k := _.kinds.tryGet(handle)) {
            return k.*;
        }
        return .Runtime;
    }

    /// Populates tracker for all expressions in `arena`.
    static fn fromArena(allocator: std.mem.Allocator, arena: *const Arena(Expression)): ExpressionKindTracker! {
        let tracker = ExpressionKindTracker.init();
        errdefer tracker.deinit(allocator);
        let i: usize = 0;
        while (i < arena.len()) {
            const h = Handle(Expression).fromUsize(i);
            try tracker.insert(allocator, h, arena.get(h));
            i += 1;
        }
        return tracker;
    }
}

fn combineKind(a: ExpressionKind, b: ExpressionKind): ExpressionKind {
    if (a == .Runtime || b == .Runtime) return .Runtime;
    if (a == .Override || b == .Override) return .Override;
    return .Const;
}

/// Detailed error produced by `ConstantEvaluator`.
/// Mirrors `naga::proc::ConstantEvaluatorError`.
pub enum ConstantEvaluatorError {
    FunctionCall,
    SubexpressionsAreNotConstant,
    InvalidBinaryOpArgs,
    InvalidUnaryOpArg,
    InvalidCastArg,
    InvalidBitcastArg,
    InvalidMathArg,
    InvalidVectorComponent,
    IndexOutOfBounds: {
        index: u32,
        len: u32,
    },
    DivisionByZero,
    RemainderByZero,
    Overflow,
    ShiftOverflow,
    NonFiniteFloat,
    OverrideNotResolved: Handle(Override),
    TypeNotConstructible,
    NotImplemented: string,
}

/// Error set for `ConstantEvaluator`.
pub err ConstEvalErr {
    NotConstant,
    InvalidOperand,
    IndexOutOfBounds,
    DivisionByZero,
    RemainderByZero,
    Overflow,
    ShiftOverflow,
    NonFiniteFloat,
    InvalidCast,
    InvalidBitcast,
    InvalidMathArg,
    UnsupportedOp,
    OutOfMemory,
}

/// Constant expression evaluator that folds compile-time / override expressions
/// inside a Naga `Module` or `Function`.
/// Mirrors `naga::proc::ConstantEvaluator`.
pub struct ConstantEvaluator {
    types: *UniqueArena(Type),
    constants: *const Arena(Constant),
    overrides: *const Arena(Override),
    global_expressions: *Arena(Expression),
    expressions: *Arena(Expression),
    tracker: ExpressionKindTracker,
    last_error: ConstantEvaluatorError? = null,

    /// Creates a `ConstantEvaluator` operating on `module.global_expressions`.
    static fn forGlobal(allocator: std.mem.Allocator, module: *Module): ConstantEvaluator! {
        const tracker = try ExpressionKindTracker.fromArena(allocator, &module.global_expressions);
        return ConstantEvaluator{
            types: &module.types,
            constants: &module.constants,
            overrides: &module.overrides,
            global_expressions: &module.global_expressions,
            expressions: &module.global_expressions,
            tracker: tracker,
            last_error: null,
        };
    }

    /// Creates a `ConstantEvaluator` operating on `func.expressions`.
    static fn forFunction(
        allocator: std.mem.Allocator,
        module: *Module,
        func: *Function,
    ): ConstantEvaluator! {
        const tracker = try ExpressionKindTracker.fromArena(allocator, &func.expressions);
        return ConstantEvaluator{
            types: &module.types,
            constants: &module.constants,
            overrides: &module.overrides,
            global_expressions: &module.global_expressions,
            expressions: &func.expressions,
            tracker: tracker,
            last_error: null,
        };
    }

    fn deinit(*_, allocator: std.mem.Allocator) {
        _.tracker.deinit(allocator);
    }

    /// Evaluates `expr` if constant-evaluable, appending the resulting expression into `_.expressions`,
    /// or appends `expr` as-is if it is a runtime expression.
    fn tryEvalAndAppend(
        *_,
        allocator: std.mem.Allocator,
        expr: Expression,
        span: Span,
    ): Handle(Expression)! {
        const kind = _.tracker.classify(expr);
        if (kind == .Runtime) {
            const h = try _.expressions.append(allocator, expr, span);
            try _.tracker.insert(allocator, h, expr);
            return h;
        }
        return _.evalAndAppend(allocator, expr, span) catch {
            const h = try _.expressions.append(allocator, expr, span);
            try _.tracker.insert(allocator, h, expr);
            return h;
        };
    }

    /// Strictly evaluates a constant `Expression` and appends the folded result.
    fn evalAndAppend(
        *_,
        allocator: std.mem.Allocator,
        expr: Expression,
        span: Span,
    ): Handle(Expression)! {
        const folded = try _.evalExpr(allocator, expr, span);
        const h = try _.expressions.append(allocator, folded, span);
        try _.tracker.insert(allocator, h, folded);
        return h;
    }

    fn evalExpr(
        *_,
        allocator: std.mem.Allocator,
        expr: Expression,
        span: Span,
    ): Expression! {
        return switch (expr) {
            .Literal | .ZeroValue => expr,
            .Constant(ch) => blk: {
                const c = _.constants.get(ch);
                break :blk _.global_expressions.get(c.init);
            },
            .Unary { op, expr: sub } => try _.evalUnary(allocator, op, sub, span),
            .Binary { op, left, right } => try _.evalBinary(allocator, op, left, right, span),
            .Select { condition, accept, reject } => try _.evalSelect(condition, accept, reject),
            .As { expr: sub, target } => try _.evalAs(allocator, sub, target, span),
            .Bitcast { expr: sub, ty } => try _.evalBitcast(allocator, sub, ty, span),
            .AccessIndex { base, index } => try _.evalAccessIndex(base, index),
            .Access { base, index } => blk: {
                const idx_val = try _.evalToU32(index);
                break :blk try _.evalAccessIndex(base, idx_val);
            },
            .Swizzle { size, vector, pattern } => try _.evalSwizzle(allocator, size, vector, pattern, span),
            .Splat { size, value } => try _.evalSplat(allocator, size, value, span),
            .Relational { fun, argument } => try _.evalRelationalExpr(allocator, fun, argument),
            .Math { fun, arg, arg1, arg2 } => try _.evalMathExpr(allocator, fun, arg, arg1, arg2, span),
            else => expr,
        };
    }

    /// Resolves a handle to a scalar `Literal` if it evaluates to one.
    fn resolveLiteral(handle: Handle(Expression)): Literal? {
        return switch (_.expressions.get(handle)) {
            .Literal(lit) => lit,
            .Constant(ch) => blk: {
                const c = _.constants.get(ch);
                break :blk switch (_.global_expressions.get(c.init)) {
                    .Literal(lit) => lit,
                    else => null,
                };
            },
            .ZeroValue(ty) => switch (_.types.get(ty).inner) {
                .Scalar(s) => Literal.zero(s),
                else => null,
            },
            else => null,
        };
    }

    /// Extracts flat scalar components from a scalar, `Splat`, or `Compose` expression.
    fn extractComponents(
        allocator: std.mem.Allocator,
        handle: Handle(Expression),
        out: *std.ArrayListUnmanaged(Literal),
    ): void! {
        switch (_.expressions.get(handle)) {
            .Literal(lit) => try out.append(allocator, lit),
            .Constant(ch) => {
                const c = _.constants.get(ch);
                switch (_.global_expressions.get(c.init)) {
                    .Literal(lit) => try out.append(allocator, lit),
                    else => return error.NotConstant,
                }
            },
            .ZeroValue(ty) => {
                switch (_.types.get(ty).inner) {
                    .Scalar(s) => {
                        const z = Literal.zero(s) ?? return error.InvalidOperand;
                        try out.append(allocator, z);
                    },
                    .Vector { size, scalar } => {
                        const z = Literal.zero(scalar) ?? return error.InvalidOperand;
                        let i: u32 = 0;
                        while (i < size.asU32()) {
                            try out.append(allocator, z);
                            i += 1;
                        }
                    },
                    else => return error.InvalidOperand,
                }
            },
            .Splat { size, value } => {
                const lit = _.resolveLiteral(value) ?? return error.NotConstant;
                let i: u32 = 0;
                while (i < size.asU32()) {
                    try out.append(allocator, lit);
                    i += 1;
                }
            },
            .Compose { components } => {
                for (c of components) {
                    try _.extractComponents(allocator, c, out);
                }
            },
            else => return error.NotConstant,
        }
    }

    fn packLiterals(
        *_,
        allocator: std.mem.Allocator,
        lits: []const Literal,
        span: Span,
    ): Expression! {
        if (lits.len == 1) {
            return .Literal(lits[0]);
        }
        const vs = VectorSize.fromUsize(lits.len) ?? return error.InvalidOperand;
        const sc = lits[0].scalar();
        const vec_ty = try _.types.insert(allocator, Type.unnamed(.Vector { size: vs, scalar: sc }), span);
        let handles = try allocator.alloc(Handle(Expression), lits.len);
        let i: usize = 0;
        while (i < lits.len) {
            handles[i] = try _.expressions.append(allocator, .Literal(lits[i]), span);
            try _.tracker.insert(allocator, handles[i], .Literal(lits[i]));
            i += 1;
        }
        return .Compose { ty: vec_ty, components: handles };
    }

    fn evalUnary(
        *_,
        allocator: std.mem.Allocator,
        op: UnaryOperator,
        sub: Handle(Expression),
        span: Span,
    ): Expression! {
        let comps = std.ArrayListUnmanaged(Literal).empty;
        defer comps.deinit(allocator);
        try _.extractComponents(allocator, sub, &comps);
        let results = std.ArrayListUnmanaged(Literal).empty;
        defer results.deinit(allocator);
        for (lit of comps.items) {
            try results.append(allocator, try evalUnaryLiteral(op, lit));
        }
        return try _.packLiterals(allocator, results.items, span);
    }

    fn evalBinary(
        *_,
        allocator: std.mem.Allocator,
        op: BinaryOperator,
        left: Handle(Expression),
        right: Handle(Expression),
        span: Span,
    ): Expression! {
        let lcomps = std.ArrayListUnmanaged(Literal).empty;
        defer lcomps.deinit(allocator);
        let rcomps = std.ArrayListUnmanaged(Literal).empty;
        defer rcomps.deinit(allocator);
        try _.extractComponents(allocator, left, &lcomps);
        try _.extractComponents(allocator, right, &rcomps);

        const count = if (lcomps.items.len > rcomps.items.len) lcomps.items.len else rcomps.items.len;
        let results = std.ArrayListUnmanaged(Literal).empty;
        defer results.deinit(allocator);
        let i: usize = 0;
        while (i < count) {
            const a = if (lcomps.items.len == 1) lcomps.items[0] else lcomps.items[i];
            const b = if (rcomps.items.len == 1) rcomps.items[0] else rcomps.items[i];
            try results.append(allocator, try evalBinaryLiteral(op, a, b));
            i += 1;
        }
        return try _.packLiterals(allocator, results.items, span);
    }

    fn evalSelect(
        *_,
        condition: Handle(Expression),
        accept: Handle(Expression),
        reject: Handle(Expression),
    ): Expression! {
        const cond_lit = _.resolveLiteral(condition) ?? return error.NotConstant;
        return switch (cond_lit) {
            .Bool(v) => if (v) _.expressions.get(accept) else _.expressions.get(reject),
            else => return error.InvalidOperand,
        };
    }

    fn evalAs(
        *_,
        allocator: std.mem.Allocator,
        sub: Handle(Expression),
        target: Scalar,
        span: Span,
    ): Expression! {
        let comps = std.ArrayListUnmanaged(Literal).empty;
        defer comps.deinit(allocator);
        try _.extractComponents(allocator, sub, &comps);
        let results = std.ArrayListUnmanaged(Literal).empty;
        defer results.deinit(allocator);
        for (lit of comps.items) {
            try results.append(allocator, try evalAsLiteral(lit, target));
        }
        return try _.packLiterals(allocator, results.items, span);
    }

    fn evalBitcast(
        *_,
        allocator: std.mem.Allocator,
        sub: Handle(Expression),
        ty: Handle(Type),
        span: Span,
    ): Expression! {
        const target_scalar = _.types.get(ty).inner.scalar() ?? return error.InvalidBitcast;
        let comps = std.ArrayListUnmanaged(Literal).empty;
        defer comps.deinit(allocator);
        try _.extractComponents(allocator, sub, &comps);
        let results = std.ArrayListUnmanaged(Literal).empty;
        defer results.deinit(allocator);
        for (lit of comps.items) {
            try results.append(allocator, try evalBitcastLiteral(lit, target_scalar));
        }
        return try _.packLiterals(allocator, results.items, span);
    }

    fn evalAccessIndex(base: Handle(Expression), index: u32): Expression! {
        return switch (_.expressions.get(base)) {
            .Compose { components } => blk: {
                if (usize(index) >= components.len) {
                    return error.IndexOutOfBounds;
                }
                break :blk _.expressions.get(components[usize(index)]);
            },
            .Splat { size, value } => blk: {
                if (index >= size.asU32()) {
                    return error.IndexOutOfBounds;
                }
                break :blk _.expressions.get(value);
            },
            .ZeroValue(ty) => switch (_.types.get(ty).inner) {
                .Vector { scalar } => .Literal(Literal.zero(scalar) ?? return error.InvalidOperand),
                .Array { base: elem_ty } => .ZeroValue(elem_ty),
                .Struct { members } => blk: {
                    if (usize(index) >= members.len) return error.IndexOutOfBounds;
                    break :blk .ZeroValue(members[usize(index)].ty);
                },
                else => return error.InvalidOperand,
            },
            else => return error.NotConstant,
        };
    }

    fn evalSwizzle(
        *_,
        allocator: std.mem.Allocator,
        size: VectorSize,
        vector: Handle(Expression),
        pattern: [4]SwizzleComponent,
        span: Span,
    ): Expression! {
        let comps = std.ArrayListUnmanaged(Literal).empty;
        defer comps.deinit(allocator);
        try _.extractComponents(allocator, vector, &comps);
        let results = std.ArrayListUnmanaged(Literal).empty;
        defer results.deinit(allocator);
        let i: usize = 0;
        while (i < size.asUsize()) {
            const c_idx = pattern[i].index();
            if (c_idx >= comps.items.len) {
                return error.IndexOutOfBounds;
            }
            try results.append(allocator, comps.items[c_idx]);
            i += 1;
        }
        return try _.packLiterals(allocator, results.items, span);
    }

    fn evalSplat(
        *_,
        allocator: std.mem.Allocator,
        size: VectorSize,
        value: Handle(Expression),
        span: Span,
    ): Expression! {
        const lit = _.resolveLiteral(value) ?? return error.NotConstant;
        let results = std.ArrayListUnmanaged(Literal).empty;
        defer results.deinit(allocator);
        let i: u32 = 0;
        while (i < size.asU32()) {
            try results.append(allocator, lit);
            i += 1;
        }
        return try _.packLiterals(allocator, results.items, span);
    }

    fn evalRelationalExpr(
        allocator: std.mem.Allocator,
        fun: RelationalFunction,
        argument: Handle(Expression),
    ): Expression! {
        let comps = std.ArrayListUnmanaged(Literal).empty;
        defer comps.deinit(allocator);
        try _.extractComponents(allocator, argument, &comps);
        return .Literal(try evalRelational(fun, comps.items));
    }

    fn evalMathExpr(
        *_,
        allocator: std.mem.Allocator,
        fun: MathFunction,
        arg: Handle(Expression),
        arg1: Handle(Expression)?,
        arg2: Handle(Expression)?,
        span: Span,
    ): Expression! {
        let a_comps = std.ArrayListUnmanaged(Literal).empty;
        defer a_comps.deinit(allocator);
        try _.extractComponents(allocator, arg, &a_comps);

        if (a1 := arg1) {
            let b_comps = std.ArrayListUnmanaged(Literal).empty;
            defer b_comps.deinit(allocator);
            try _.extractComponents(allocator, a1, &b_comps);

            if (fun == .Dot && a_comps.items.len == b_comps.items.len && a_comps.items.len > 0) {
                let acc = try evalBinaryLiteral(.Multiply, a_comps.items[0], b_comps.items[0]);
                let i: usize = 1;
                while (i < a_comps.items.len) {
                    const prod = try evalBinaryLiteral(.Multiply, a_comps.items[i], b_comps.items[i]);
                    acc = try evalBinaryLiteral(.Add, acc, prod);
                    i += 1;
                }
                return .Literal(acc);
            }

            if (a2 := arg2) {
                let c_comps = std.ArrayListUnmanaged(Literal).empty;
                defer c_comps.deinit(allocator);
                try _.extractComponents(allocator, a2, &c_comps);
                let results = std.ArrayListUnmanaged(Literal).empty;
                defer results.deinit(allocator);
                let i: usize = 0;
                while (i < a_comps.items.len) {
                    const bv = if (b_comps.items.len == 1) b_comps.items[0] else b_comps.items[i];
                    const cv = if (c_comps.items.len == 1) c_comps.items[0] else c_comps.items[i];
                    try results.append(allocator, try evalMathTernary(fun, a_comps.items[i], bv, cv));
                    i += 1;
                }
                return try _.packLiterals(allocator, results.items, span);
            }

            let results = std.ArrayListUnmanaged(Literal).empty;
            defer results.deinit(allocator);
            let i: usize = 0;
            while (i < a_comps.items.len) {
                const bv = if (b_comps.items.len == 1) b_comps.items[0] else b_comps.items[i];
                try results.append(allocator, try evalMathBinary(fun, a_comps.items[i], bv));
                i += 1;
            }
            return try _.packLiterals(allocator, results.items, span);
        }

        let results = std.ArrayListUnmanaged(Literal).empty;
        defer results.deinit(allocator);
        for (lit of a_comps.items) {
            try results.append(allocator, try evalMathUnary(fun, lit));
        }
        return try _.packLiterals(allocator, results.items, span);
    }

    /// Evaluates a constant expression to a `u32` (used for array sizes, indices, workgroup sizes).
    fn evalToU32(handle: Handle(Expression)): u32! {
        const lit = _.resolveLiteral(handle) ?? return error.NotConstant;
        return lit.getIndex() ?? return error.InvalidCast;
    }

    /// Evaluates a constant expression to an `i32`.
    fn evalToI32(handle: Handle(Expression)): i32! {
        const lit = _.resolveLiteral(handle) ?? return error.NotConstant;
        return switch (lit) {
            .I32(v) => v,
            .AbstractInt(v) => i32(v),
            .U32(v) => if (v <= std.math.maxInt(i32)) i32(v) else return error.Overflow,
            else => return error.InvalidCast,
        };
    }

    /// Evaluates a constant expression to a `bool`.
    fn evalToBool(handle: Handle(Expression)): bool! {
        const lit = _.resolveLiteral(handle) ?? return error.NotConstant;
        return switch (lit) {
            .Bool(v) => v,
            else => return error.InvalidCast,
        };
    }

    /// Evaluates a constant expression to an `f32`.
    fn evalToF32(handle: Handle(Expression)): f32! {
        const lit = _.resolveLiteral(handle) ?? return error.NotConstant;
        const v = lit.asF64() ?? return error.InvalidCast;
        return f32(v);
    }
}
