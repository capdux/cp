// WGSL Lowerer Core: Lowerer state, GlobalContext, StatementContext, ExpressionContext,
// TemplateListIter, module/global/type/struct/binding/entry-point/function-signature lowering.
// Ported from `naga-31.0.1/src/front/wgsl/lower/{mod,template_list}.rs`.

const std = @import("std");
import { ManagedVec } from "cap:col";
import { Span } from "./span.cp";
import { Handle, Range, Arena, UniqueArena } from "./arena.cp";
import {
    Type, TypeInner, Scalar, ScalarKind, VectorSize, CooperativeSize, CooperativeRole,
    AddressSpace, StorageAccess, StorageFormat, BuiltIn, Binding as IrBinding,
    ResourceBinding as IrResourceBinding, MemoryDecorations, StructMember as IrStructMember,
    ArraySize, OverrideRef, ImageDimension, ImageClass, Interpolation, Sampling,
} from "./ir_types.cp";
import {
    Expression as IrExpression, Literal as IrLiteral, Constant as IrConstant,
    Override as IrOverride, GlobalVariable as IrGlobalVariable, LocalVariable as IrLocalVariable,
    UnaryOperator, BinaryOperator, SwizzleComponent, AtomicFunction, FunctionRef,
} from "./ir_expr.cp";
import {
    Block as IrBlock, Statement as IrStatement, Function as IrFunction,
    FunctionArgument as IrFunctionArgument, FunctionResult as IrFunctionResult,
    EntryPoint as IrEntryPoint, MeshStageInfo, MeshOutputTopology, ShaderStage,
    EarlyDepthTest, Module as IrModule, NamedExpressions, DiagnosticFilterNode,
    PredeclaredType as IrPredeclaredType,
} from "./ir_stmt.cp";
import { formatTypeInnerWgsl, scalarToWgsl } from "./common.cp";
import { applyDefaultInterpolation, generateRayDescType, generateRayIntersectionType } from "./front_common.cp";
import { Emitter, ensureBlockReturns } from "./proc_emitter.cp";
import { Typifier, TypeResolution, ResolveContext } from "./proc_typifier.cp";
import { Layouter, Alignment, TypeLayout, MAX_TYPE_SIZE } from "./proc_layouter.cp";
import { ExpressionKind, ExpressionKindTracker, ConstantEvaluator } from "./proc_const_eval.cp";
import {
    EnableExtensions, Ident, Local as AstLocal, IdentExpr, TemplateElaboratedIdent,
    Binding as AstBinding, ResourceBinding as AstResourceBinding, Expression as AstExpression,
    Block as AstBlock, Function as AstFunction, EntryPoint as AstEntryPoint,
    GlobalVariable as AstGlobalVariable, Struct as AstStruct, TypeAlias as AstTypeAlias,
    Const as AstConst, Override as AstOverride, GlobalDecl, TranslationUnit,
} from "./front_wgsl_ast.cp";
import {
    TypeGenerator, PredeclaredType as WgslPredeclaredType, mapAddressSpace, mapAccessMode,
    mapRayFlag, mapCooperativeRole, mapStorageFormat, mapPredeclaredType,
} from "./front_wgsl_conv.cp";
import {
    Error as WgslError, InvalidAssignmentType, ArgCountRange, TypeMismatchError, AutoConversionLeafScalarError,
} from "./front_wgsl_error.cp";

// ============================================================================
// Core Lowering Error & Hook Types
// ============================================================================

/// Error set returned by WGSL lowering routines. Detailed diagnostics are stored in `Lowerer.last_error`.
pub err LowerErr {
    LowerFailed,
    OutOfMemory,
}

/// Classification of a WGSL type constructor head (full or partial/inferred).
/// Mirrors `naga::front::wgsl::lower::construction::Constructor<Handle<Type>>`.
pub enum ConstructorKind {
    PartialVector: { size: VectorSize },
    PartialMatrix: { columns: VectorSize, rows: VectorSize },
    PartialArray,
    Type: Handle(Type),

    fn isArray(): bool {
        return switch (_) { .PartialArray => true, else => false };
    }

    fn isPartial(): bool {
        return switch (_) { .Type => false, else => true };
    }
}

/// Callback hooks connecting `core`, `expr`, and `stmt` without circular imports.
pub type ExprHookFn = *const fn (*Lowerer, Handle(AstExpression), *ExpressionContext, bool) anyerror!Handle(IrExpression);
pub type BlockHookFn = *const fn (*Lowerer, *const AstBlock, bool, *StatementContext) anyerror!IrBlock;
pub type TryAutoConvHookFn = *const fn (*Lowerer, *ExpressionContext, Handle(IrExpression), TypeResolution, Span) anyerror!Handle(IrExpression);
pub type ConcretizeHookFn = *const fn (*Lowerer, *ExpressionContext, Handle(IrExpression)) anyerror!Handle(IrExpression);
pub type ConstructHookFn = *const fn (*Lowerer, Span, ConstructorKind, Span, []const Handle(AstExpression), *ExpressionContext) anyerror!Handle(IrExpression);
pub type LeafScalarConvHookFn = *const fn (*Lowerer, *ExpressionContext, Handle(IrExpression), Scalar, Span) anyerror!Handle(IrExpression);
pub type ConsensusHookFn = *const fn (*ExpressionContext, Scalar?, []const Handle(IrExpression)) Scalar?;
pub type ConvertSliceLeafHookFn = *const fn (*Lowerer, *ExpressionContext, []Handle(IrExpression), Scalar) anyerror!void;

// ============================================================================
// Core Auxiliary Types (Declared, Typed, Components, LoweredGlobalDecl, etc.)
// ============================================================================

/// Whether a local declaration is a compile-time `const` or a runtime binding (`let` / `var` / arg).
/// Mirrors `naga::front::wgsl::lower::Declared<T>`.
pub fn Declared(comptime T: type): type {
    return union(enum) {
        Const: T,
        Runtime: T,

        pub fn runtime(): T {
            return switch (_) {
                .Const(v) => v,
                .Runtime(v) => v,
            };
        }

        pub fn constTime(): T? {
            return switch (_) {
                .Const(v) => v,
                .Runtime => null,
            };
        }

        pub fn isConst(): bool {
            return switch (_) {
                .Const => true,
                .Runtime => false,
            };
        }
    };
}

/// WGSL value vs. reference distinction for applying the WGSL Load Rule.
/// Mirrors `naga::front::wgsl::lower::Typed<T>`.
pub fn Typed(comptime T: type): type {
    return union(enum) {
        Reference: T,
        Plain: T,

        pub fn unwrap(): T {
            return switch (_) {
                .Reference(v) => v,
                .Plain(v) => v,
            };
        }

        pub fn asRef(): T? {
            return switch (_) {
                .Reference(v) => v,
                .Plain => null,
            };
        }

        pub fn asPlain(): T? {
            return switch (_) {
                .Reference => null,
                .Plain(v) => v,
            };
        }

        pub fn isReference(): bool {
            return switch (_) {
                .Reference => true,
                .Plain => false,
            };
        }
    };
}

/// Alias for a typed IR expression handle (`Typed<Handle<IrExpression>>`).
pub type TypedExpr = Typed(Handle(IrExpression));

/// Alias for a declared typed IR expression handle in `StatementContext.local_table`.
pub type DeclaredTypedExpr = Declared(TypedExpr);

/// A single vector component index or a multi-component swizzle pattern.
/// Mirrors `naga::front::wgsl::lower::Components`.
pub enum Components {
    Single: u32,
    Swizzle: {
        size: VectorSize,
        pattern: [4]SwizzleComponent,
    },

    static fn letterComponent(letter: u8): SwizzleComponent? {
        return switch (letter) {
            'x', 'r' => .X,
            'y', 'g' => .Y,
            'z', 'b' => .Z,
            'w', 'a' => .W,
            else => null,
        };
    }

    static fn isXyzw(letter: u8): bool {
        return letter == 'x' || letter == 'y' || letter == 'z' || letter == 'w';
    }

    static fn isRgba(letter: u8): bool {
        return letter == 'r' || letter == 'g' || letter == 'b' || letter == 'a';
    }

    static fn singleComponent(field_str: string): u32? {
        if (field_str.len != 1) return null;
        const comp = Components.letterComponent(field_str[0]) ?? return null;
        return comp.index();
    }

    /// Parses a WGSL vector member/swizzle string (e.g. `"x"`, `"xy"`, `"rgba"`, `"wzy"`).
    /// Returns `null` if invalid or if `xyzw` and `rgba` sets are mixed.
    static fn parse(field_str: string): Components? {
        if (field_str.len == 1) {
            const idx = Components.singleComponent(field_str) ?? return null;
            return .Single(idx);
        }
        const vec_size: VectorSize = switch (field_str.len) {
            2 => .Bi,
            3 => .Tri,
            4 => .Quad,
            else => return null,
        };
        let all_xyzw: bool = true;
        let all_rgba: bool = true;
        let pattern: [4]SwizzleComponent = [.X, .X, .X, .X];
        let i: usize = 0;
        while (i < field_str.len) {
            const ch = field_str[i];
            if (!Components.isXyzw(ch)) all_xyzw = false;
            if (!Components.isRgba(ch)) all_rgba = false;
            pattern[i] = Components.letterComponent(ch) ?? return null;
            i += 1;
        }
        if (!all_xyzw && !all_rgba) return null;
        return .Swizzle { size: vec_size, pattern: pattern };
    }
}

/// An `ast::GlobalDecl` lowered into its Naga IR handle.
/// Mirrors `naga::front::wgsl::lower::LoweredGlobalDecl`.
pub enum LoweredGlobalDecl {
    Function: { handle: Handle(IrFunction), must_use: bool },
    Var: Handle(IrGlobalVariable),
    Const: Handle(IrConstant),
    Override: Handle(IrOverride),
    Type: Handle(Type),
    EntryPoint: usize,
}

/// Whether a declaration accepts abstract types or concretizes them.
/// Mirrors `naga::front::wgsl::lower::AbstractRule`.
pub enum AbstractRule: u8 {
    Concretize = 0,
    Allow = 1,
}

/// Whether `@must_use` applies to a call expression.
/// Mirrors `naga::front::wgsl::lower::MustUse`.
pub enum MustUse: u8 {
    Yes = 0,
    No = 1,

    static fn fromBool(val: bool): MustUse { return if (val) .Yes else .No; }
    fn isYes(): bool { return _ == .Yes; }
}

/// Positional argument consumer for built-in function lowering.
/// Mirrors `naga::front::wgsl::lower::ArgumentContext`.
pub struct ArgumentContext {
    args: []const Handle(AstExpression),
    cursor: usize = 0,
    min_args: u32,
    args_used: u32 = 0,
    total_args: u32,
    span: Span,

    static fn init(args: []const Handle(AstExpression), min_args: u32, span: Span): ArgumentContext {
        return ArgumentContext{
            args: args, cursor: 0, min_args: min_args, args_used: 0, total_args: u32(args.len), span: span,
        };
    }

    fn remaining(): usize { return _.args.len - _.cursor; }
    fn hasNext(): bool { return _.cursor < _.args.len; }
    fn peek(): Handle(AstExpression)? { return if (_.cursor < _.args.len) _.args[_.cursor] else null; }

    fn next(*_, lowerer: *Lowerer): Handle(AstExpression)! {
        if (_.cursor < _.args.len) {
            const arg = _.args[_.cursor];
            _.cursor += 1;
            _.args_used += 1;
            return arg;
        }
        return lowerer.fail(.WrongArgumentCount {
            span: _.span, expected: ArgCountRange.range(_.min_args, _.args_used + 1), found: _.total_args,
        });
    }

    fn nextOpt(*_): Handle(AstExpression)? {
        if (_.cursor < _.args.len) {
            const arg = _.args[_.cursor];
            _.cursor += 1;
            _.args_used += 1;
            return arg;
        }
        return null;
    }

    fn finish(lowerer: *Lowerer): void! {
        if (_.cursor < _.args.len) {
            return lowerer.fail(.WrongArgumentCount {
                span: _.span, expected: ArgCountRange.range(_.min_args, _.args_used), found: _.total_args,
            });
        }
    }
}

// ============================================================================
// Maps for Lowered Globals, Locals, and Named Expressions
// ============================================================================

pub struct GlobalDeclEntry {
    name: string,
    decl: LoweredGlobalDecl,
}

/// Ordered string-to-`LoweredGlobalDecl` symbol map for module-scope declarations.
pub struct GlobalDeclMap {
    entries: ManagedVec<GlobalDeclEntry> = ManagedVec<GlobalDeclEntry>.init(std.heap.page_allocator),

    static fn init(): GlobalDeclMap { return GlobalDeclMap{ entries: ManagedVec<GlobalDeclEntry>.init(std.heap.page_allocator) }; }
    fn deinit(*_, allocator: std.mem.Allocator) { * = allocator; _.entries.deinit(); }
    fn clear(*_) { _.entries.clearRetainingCapacity(); }
    fn len(): usize { return _.entries.items.len; }
    fn contains(decl_name: string): bool { return _.get(decl_name) != null; }

    fn put(*_, allocator: std.mem.Allocator, decl_name: string, decl: LoweredGlobalDecl): void! {
        for (*e of _.entries.items) {
            if (std.mem.eql(u8, e.name, decl_name)) {
                e.decl = decl;
                return;
            }
        }
        if (_.entries.capacity() == 0) {
            _.entries.alloc = allocator;
        }
        try _.entries.push(GlobalDeclEntry{ name: decl_name, decl: decl });
    }

    fn get(decl_name: string): LoweredGlobalDecl? {
        for (e of _.entries.items) {
            if (std.mem.eql(u8, e.name, decl_name)) return e.decl;
        }
        return null;
    }
}

pub struct LocalDeclEntry {
    handle: Handle(AstLocal),
    value: DeclaredTypedExpr,
}

/// Map from `Handle(AstLocal)` to `DeclaredTypedExpr` inside a function.
pub struct LocalDeclMap {
    entries: ManagedVec<LocalDeclEntry> = ManagedVec<LocalDeclEntry>.init(std.heap.page_allocator),

    static fn init(): LocalDeclMap { return LocalDeclMap{ entries: ManagedVec<LocalDeclEntry>.init(std.heap.page_allocator) }; }
    fn deinit(*_, allocator: std.mem.Allocator) { * = allocator; _.entries.deinit(); }
    fn clear(*_) { _.entries.clearRetainingCapacity(); }

    fn put(*_, allocator: std.mem.Allocator, handle: Handle(AstLocal), value: DeclaredTypedExpr): void! {
        for (*e of _.entries.items) {
            if (e.handle.eql(handle)) {
                e.value = value;
                return;
            }
        }
        if (_.entries.capacity() == 0) {
            _.entries.alloc = allocator;
        }
        try _.entries.push(LocalDeclEntry{ handle: handle, value: value });
    }

    fn get(handle: Handle(AstLocal)): DeclaredTypedExpr? {
        for (e of _.entries.items) {
            if (e.handle.eql(handle)) return e.value;
        }
        return null;
    }
}

pub struct NamedExprSpanEntry {
    handle: Handle(IrExpression),
    name: string,
    span: Span,
}

/// Map from `Handle(IrExpression)` to `(name, span)` for `let` bindings and arguments.
pub struct NamedExprSpanMap {
    entries: ManagedVec<NamedExprSpanEntry> = ManagedVec<NamedExprSpanEntry>.init(std.heap.page_allocator),

    static fn init(): NamedExprSpanMap { return NamedExprSpanMap{ entries: ManagedVec<NamedExprSpanEntry>.init(std.heap.page_allocator) }; }
    fn deinit(*_, allocator: std.mem.Allocator) { * = allocator; _.entries.deinit(); }

    fn put(*_, allocator: std.mem.Allocator, handle: Handle(IrExpression), expr_name: string, span: Span): void! {
        for (*e of _.entries.items) {
            if (e.handle.eql(handle)) {
                e.name = expr_name;
                e.span = span;
                return;
            }
        }
        if (_.entries.capacity() == 0) {
            _.entries.alloc = allocator;
        }
        try _.entries.push(NamedExprSpanEntry{ handle: handle, name: expr_name, span: span });
    }

    fn getSpan(handle: Handle(IrExpression)): Span? {
        for (e of _.entries.items) {
            if (e.handle.eql(handle)) return e.span;
        }
        return null;
    }

    fn getName(handle: Handle(IrExpression)): string? {
        for (e of _.entries.items) {
            if (e.handle.eql(handle)) return e.name;
        }
        return null;
    }

    fn copyToNamedExpressions(allocator: std.mem.Allocator, dst: *NamedExpressions): void! {
        for (e of _.entries.items) {
            try dst.insert(allocator, e.handle, e.name);
        }
    }
}

// ============================================================================
// Context Hierarchy: GlobalContext, StatementContext, ExpressionContext
// ============================================================================

/// State for constructing a Naga `IrModule` at module scope.
/// Mirrors `naga::front::wgsl::lower::GlobalContext`.
pub struct GlobalContext {
    allocator: std.mem.Allocator,
    enable_extensions: EnableExtensions,
    ast_expressions: *const Arena(AstExpression),
    globals: *GlobalDeclMap,
    module: *IrModule,
    const_typifier: *Typifier,
    layouter: *Layouter,
    global_expression_kind_tracker: *ExpressionKindTracker,

    fn asConst(*_): ExpressionContext {
        return ExpressionContext{
            allocator: _.allocator, enable_extensions: _.enable_extensions,
            ast_expressions: _.ast_expressions, globals: _.globals, module: _.module,
            const_typifier: _.const_typifier, layouter: _.layouter,
            global_expression_kind_tracker: _.global_expression_kind_tracker,
            expr_type: .Constant(null),
        };
    }

    fn asOverride(*_): ExpressionContext {
        return ExpressionContext{
            allocator: _.allocator, enable_extensions: _.enable_extensions,
            ast_expressions: _.ast_expressions, globals: _.globals, module: _.module,
            const_typifier: _.const_typifier, layouter: _.layouter,
            global_expression_kind_tracker: _.global_expression_kind_tracker,
            expr_type: .Override,
        };
    }

    fn ensureTypeExists(*_, type_name: string?, inner: TypeInner): Handle(Type)! {
        return try _.module.types.insert(_.allocator, Type{ name: type_name, inner: inner }, Span.UNDEFINED);
    }

    fn lookupGlobal(decl_name: string): LoweredGlobalDecl? { return _.globals.get(decl_name); }
    fn putGlobal(*_, decl_name: string, decl: LoweredGlobalDecl): void! { try _.globals.put(_.allocator, decl_name, decl); }
}

/// Function-local expression lowering context.
/// Mirrors `naga::front::wgsl::lower::LocalExpressionContext`.
pub struct LocalExpressionContext {
    local_table: *const LocalDeclMap,
    function: *IrFunction,
    block: *IrBlock,
    emitter: *Emitter,
    typifier: *Typifier,
    local_expression_kind_tracker: *ExpressionKindTracker,
}

/// Discriminates whether expressions are lowered into `Module.global_expressions`
/// (const / override) or `Function.expressions` (runtime / local const).
/// Mirrors `naga::front::wgsl::lower::ExpressionContextType`.
pub enum ExpressionContextType {
    Constant: LocalExpressionContext?,
    Override,
    Runtime: LocalExpressionContext,

    fn isConst(): bool { return switch (_) { .Constant => true, else => false }; }
    fn isOverride(): bool { return switch (_) { .Override => true, else => false }; }
    fn isRuntime(): bool { return switch (_) { .Runtime => true, else => false }; }

    fn localCtx(): LocalExpressionContext? {
        return switch (_) {
            .Runtime(lctx) => lctx,
            .Constant(opt) => opt,
            .Override => null,
        };
    }
}

/// State for lowering statements inside a function body.
/// Mirrors `naga::front::wgsl::lower::StatementContext`.
pub struct StatementContext {
    allocator: std.mem.Allocator,
    enable_extensions: EnableExtensions,
    ast_expressions: *const Arena(AstExpression),
    globals: *GlobalDeclMap,
    local_table: *LocalDeclMap,
    const_typifier: *Typifier,
    typifier: *Typifier,
    layouter: *Layouter,
    function: *IrFunction,
    named_expressions: *NamedExprSpanMap,
    module: *IrModule,
    local_expression_kind_tracker: *ExpressionKindTracker,
    global_expression_kind_tracker: *ExpressionKindTracker,

    fn asConst(*_, block: *IrBlock, emitter: *Emitter): ExpressionContext {
        return ExpressionContext{
            allocator: _.allocator, enable_extensions: _.enable_extensions,
            ast_expressions: _.ast_expressions, globals: _.globals, module: _.module,
            const_typifier: _.const_typifier, layouter: _.layouter,
            global_expression_kind_tracker: _.global_expression_kind_tracker,
            expr_type: .Constant(LocalExpressionContext{
                local_table: _.local_table, function: _.function, block: block,
                emitter: emitter, typifier: _.typifier,
                local_expression_kind_tracker: _.local_expression_kind_tracker,
            }),
        };
    }

    fn asExpression(*_, block: *IrBlock, emitter: *Emitter): ExpressionContext {
        return ExpressionContext{
            allocator: _.allocator, enable_extensions: _.enable_extensions,
            ast_expressions: _.ast_expressions, globals: _.globals, module: _.module,
            const_typifier: _.const_typifier, layouter: _.layouter,
            global_expression_kind_tracker: _.global_expression_kind_tracker,
            expr_type: .Runtime(LocalExpressionContext{
                local_table: _.local_table, function: _.function, block: block,
                emitter: emitter, typifier: _.typifier,
                local_expression_kind_tracker: _.local_expression_kind_tracker,
            }),
        };
    }

    fn asGlobal(*_): GlobalContext {
        return GlobalContext{
            allocator: _.allocator, enable_extensions: _.enable_extensions,
            ast_expressions: _.ast_expressions, globals: _.globals, module: _.module,
            const_typifier: _.const_typifier, layouter: _.layouter,
            global_expression_kind_tracker: _.global_expression_kind_tracker,
        };
    }

    /// Determines why an assignment target expression is invalid (immutable `let` binding, swizzle, or other).
    fn invalidAssignmentType(expr: Handle(IrExpression)): InvalidAssignmentType {
        if (sp := _.named_expressions.getSpan(expr)) {
            return .ImmutableBinding(sp);
        }
        return switch (_.function.expressions.get(expr)) {
            .Swizzle => .Swizzle,
            .Access { base } => _.invalidAssignmentType(base),
            .AccessIndex { base } => _.invalidAssignmentType(base),
            else => .Other,
        };
    }
}

/// Pair of `(ImageClass, arrayed)` returned by `ExpressionContext.imageData`.
pub struct ImageDataInfo {
    img_class: ImageClass,
    arrayed: bool,
}

/// Pair of `(enumerant_name, span)` returned by `ExpressionContext.enumerant`.
pub struct EnumerantInfo {
    ident: string,
    span: Span,
}

/// State for lowering a WGSL expression into Naga IR.
/// Mirrors `naga::front::wgsl::lower::ExpressionContext`.
pub struct ExpressionContext {
    allocator: std.mem.Allocator,
    enable_extensions: EnableExtensions,
    ast_expressions: *const Arena(AstExpression),
    globals: *GlobalDeclMap,
    module: *IrModule,
    const_typifier: *Typifier,
    layouter: *Layouter,
    global_expression_kind_tracker: *ExpressionKindTracker,
    expr_type: ExpressionContextType,

    fn asGlobal(*_): GlobalContext {
        return GlobalContext{
            allocator: _.allocator, enable_extensions: _.enable_extensions,
            ast_expressions: _.ast_expressions, globals: _.globals, module: _.module,
            const_typifier: _.const_typifier, layouter: _.layouter,
            global_expression_kind_tracker: _.global_expression_kind_tracker,
        };
    }

    fn asConst(*_): ExpressionContext {
        return ExpressionContext{
            allocator: _.allocator, enable_extensions: _.enable_extensions,
            ast_expressions: _.ast_expressions, globals: _.globals, module: _.module,
            const_typifier: _.const_typifier, layouter: _.layouter,
            global_expression_kind_tracker: _.global_expression_kind_tracker,
            expr_type: .Constant(null),
        };
    }

    fn asOverride(*_): ExpressionContext {
        return ExpressionContext{
            allocator: _.allocator, enable_extensions: _.enable_extensions,
            ast_expressions: _.ast_expressions, globals: _.globals, module: _.module,
            const_typifier: _.const_typifier, layouter: _.layouter,
            global_expression_kind_tracker: _.global_expression_kind_tracker,
            expr_type: .Override,
        };
    }

    fn exprArena(*_): *Arena(IrExpression) {
        return switch (_.expr_type) {
            .Runtime(lctx) => &lctx.function.expressions,
            .Constant(opt) => if (lctx := opt) &lctx.function.expressions else &_.module.global_expressions,
            .Override => &_.module.global_expressions,
        };
    }

    fn exprArenaConst(): *const Arena(IrExpression) {
        return switch (_.expr_type) {
            .Runtime(lctx) => &lctx.function.expressions,
            .Constant(opt) => if (lctx := opt) &lctx.function.expressions else &_.module.global_expressions,
            .Override => &_.module.global_expressions,
        };
    }

    fn activeTypifier(*_): *Typifier {
        return switch (_.expr_type) {
            .Runtime(lctx) => lctx.typifier,
            .Constant(opt) => if (lctx := opt) lctx.typifier else _.const_typifier,
            .Override => _.const_typifier,
        };
    }

    fn activeTypifierConst(): *const Typifier {
        return switch (_.expr_type) {
            .Runtime(lctx) => lctx.typifier,
            .Constant(opt) => if (lctx := opt) lctx.typifier else _.const_typifier,
            .Override => _.const_typifier,
        };
    }

    fn activeTracker(*_): *ExpressionKindTracker {
        return switch (_.expr_type) {
            .Runtime(lctx) => lctx.local_expression_kind_tracker,
            .Constant(opt) => if (lctx := opt) lctx.local_expression_kind_tracker else _.global_expression_kind_tracker,
            .Override => _.global_expression_kind_tracker,
        };
    }

    static fn buildConstEvaluator(
        module: *IrModule, arena: *Arena(IrExpression), tracker: ExpressionKindTracker,
    ): ConstantEvaluator {
        return ConstantEvaluator{
            types: &module.types, constants: &module.constants, overrides: &module.overrides,
            global_expressions: &module.global_expressions, expressions: arena,
            tracker: tracker, last_error: null,
        };
    }

    /// Appends `expr` to the active expression arena, evaluating constant expressions when appropriate.
    fn appendExpression(*_, lowerer: *Lowerer, expr: IrExpression, span: Span): Handle(IrExpression)! {
        const is_const_ctx = _.expr_type.isConst();
        const is_override_ctx = _.expr_type.isOverride();
        const mod = _.module;
        const alloc = _.allocator;
        const arena: *Arena(IrExpression) = switch (_.expr_type) {
            .Runtime(lctx) => &lctx.function.expressions,
            .Constant(opt) => if (lctx := opt) &lctx.function.expressions else &mod.global_expressions,
            .Override => &mod.global_expressions,
        };
        const tracker: *ExpressionKindTracker = switch (_.expr_type) {
            .Runtime(lctx) => lctx.local_expression_kind_tracker,
            .Constant(opt) => if (lctx := opt) lctx.local_expression_kind_tracker else _.global_expression_kind_tracker,
            .Override => _.global_expression_kind_tracker,
        };

        if (is_const_ctx) {
            let eval = ExpressionContext.buildConstEvaluator(mod, arena, tracker.*);
            const handle = eval.evalAndAppend(alloc, expr, span) catch {
                tracker.* = eval.tracker;
                const ce_err = eval.last_error ?? .SubexpressionsAreNotConstant;
                return lowerer.fail(.ConstantEvaluator { err: ce_err, span: span });
            };
            tracker.* = eval.tracker;
            return handle;
        }

        if (is_override_ctx) {
            let eval = ExpressionContext.buildConstEvaluator(mod, arena, tracker.*);
            const handle = try eval.tryEvalAndAppend(alloc, expr, span);
            tracker.* = eval.tracker;
            return handle;
        }

        if (tracker.classify(expr) == .Const) {
            let eval = ExpressionContext.buildConstEvaluator(mod, arena, tracker.*);
            const handle = eval.tryEvalAndAppend(alloc, expr, span) catch {
                tracker.* = eval.tracker;
                const h = try arena.append(alloc, expr, span);
                try tracker.insert(alloc, h, expr);
                return h;
            };
            tracker.* = eval.tracker;
            return handle;
        }

        const h = try arena.append(alloc, expr, span);
        try tracker.insert(alloc, h, expr);
        return h;
    }

    fn isConst(handle: Handle(IrExpression)): bool {
        return switch (_.expr_type) {
            .Runtime(lctx) => lctx.local_expression_kind_tracker.isConst(handle),
            .Constant(opt) => if (lctx := opt) lctx.local_expression_kind_tracker.isConst(handle) else _.global_expression_kind_tracker.isConst(handle),
            .Override => _.global_expression_kind_tracker.isConst(handle),
        };
    }

    fn getExpressionSpan(handle: Handle(IrExpression)): Span { return _.exprArenaConst().getSpan(handle); }
    fn getExpr(handle: Handle(IrExpression)): IrExpression { return _.exprArenaConst().get(handle); }

    /// Looks up a local declaration by `Handle(AstLocal)` in the current function context.
    fn local(lowerer: *Lowerer, handle: Handle(AstLocal), span: Span): TypedExpr! {
        const lctx = _.expr_type.localCtx() ?? return lowerer.fail(.UnexpectedOperationInConstContext(span));
        const decl = lctx.local_table.get(handle) ?? return lowerer.fail(.Internal("unresolved local handle"));
        if (_.expr_type.isConst()) {
            return decl.constTime() ?? return lowerer.fail(.UnexpectedOperationInConstContext(span));
        }
        return decl.runtime();
    }

    /// Ensures the active `Typifier` has resolved all expressions up through `handle`.
    fn growTypes(*_, lowerer: *Lowerer, handle: Handle(IrExpression)): void! {
        let empty_locals = Arena(IrLocalVariable).init();
        if (lctx := _.expr_type.localCtx()) {
            const rctx = ResolveContext.withLocals(
                _.module, &lctx.function.local_variables, lctx.function.arguments.items,
            );
            lctx.typifier.grow(_.allocator, handle, &lctx.function.expressions, &rctx) catch {
                return lowerer.fail(.InvalidResolve(.UnsupportedExpression));
            };
        } else {
            const rctx = ResolveContext.withLocals(_.module, &empty_locals, []);
            _.const_typifier.grow(_.allocator, handle, &_.module.global_expressions, &rctx) catch {
                return lowerer.fail(.InvalidResolve(.UnsupportedExpression));
            };
        }
    }

    fn resolveType(*_, lowerer: *Lowerer, handle: Handle(IrExpression)): TypeResolution! {
        try _.growTypes(lowerer, handle);
        return _.activeTypifierConst().get(handle);
    }

    fn resolveTypeInner(*_, lowerer: *Lowerer, handle: Handle(IrExpression)): TypeInner! {
        const res = try _.resolveType(lowerer, handle);
        return res.innerWith(&_.module.types);
    }

    fn registerType(*_, lowerer: *Lowerer, handle: Handle(IrExpression)): Handle(Type)! {
        const res = try _.resolveType(lowerer, handle);
        return switch (res) {
            .Handle(h) => h,
            .Value(inner) => try _.module.types.insert(_.allocator, Type.unnamed(inner), Span.UNDEFINED),
        };
    }

    /// Extracts `(ImageClass, arrayed)` for an image expression, or fails with `Error.BadTexture`.
    fn imageData(*_, lowerer: *Lowerer, image: Handle(IrExpression), span: Span): ImageDataInfo! {
        const inner = try _.resolveTypeInner(lowerer, image);
        return switch (inner) {
            .Image { class: img_cls, arrayed } => ImageDataInfo{ img_class: img_cls, arrayed: arrayed },
            else => lowerer.fail(.BadTexture(span)),
        };
    }

    fn prepareArgs(args: []const Handle(AstExpression), min_args: u32, span: Span): ArgumentContext {
        return ArgumentContext.init(args, min_args, span);
    }

    /// Inserts vector `Splat` for mixed scalar/vector binary arithmetic (`+`, `-`, `/`, `%`).
    fn binaryOpSplat(
        *_, lowerer: *Lowerer, op: BinaryOperator,
        left: *Handle(IrExpression), right: *Handle(IrExpression),
    ): void! {
        if (op != .Add && op != .Subtract && op != .Divide && op != .Modulo) return;
        const left_inner = try _.resolveTypeInner(lowerer, left.*);
        const right_inner = try _.resolveTypeInner(lowerer, right.*);
        switch (left_inner) {
            .Vector { size } => switch (right_inner) {
                .Scalar => {
                    right.* = try _.appendExpression(
                        lowerer, .Splat { size: size, value: right.* }, _.getExpressionSpan(right.*),
                    );
                },
                else => {},
            },
            .Scalar => switch (right_inner) {
                .Vector { size } => {
                    left.* = try _.appendExpression(
                        lowerer, .Splat { size: size, value: left.* }, _.getExpressionSpan(left.*),
                    );
                },
                else => {},
            },
            else => {},
        }
    }

    /// Appends an expression not covered by `Statement.Emit` (e.g. `CallResult`, `AtomicResult`).
    fn interruptEmitter(*_, lowerer: *Lowerer, expression: IrExpression, span: Span): Handle(IrExpression)! {
        if (lctx := _.expr_type.localCtx()) {
            try lctx.emitter.finishInto(_.allocator, &lctx.function.expressions, lctx.block, Span.UNDEFINED);
        }
        const result = try _.appendExpression(lowerer, expression, span);
        if (lctx := _.expr_type.localCtx()) {
            lctx.emitter.start(&lctx.function.expressions);
        }
        return result;
    }

    /// Pushes a statement into the active function block, flushing and restarting the emitter.
    fn pushStatement(*_, lowerer: *Lowerer, stmt: IrStatement, span: Span): void! {
        const lctx = _.expr_type.localCtx() ?? return lowerer.fail(.UnexpectedOperationInConstContext(span));
        try lctx.emitter.finishInto(_.allocator, &lctx.function.expressions, lctx.block, Span.UNDEFINED);
        try lctx.block.push(_.allocator, stmt, span);
        lctx.emitter.start(&lctx.function.expressions);
    }

    /// Applies the WGSL Load Rule: loads references (rejecting atomics), leaves plain values unchanged.
    fn applyLoadRule(*_, lowerer: *Lowerer, expr: TypedExpr): Handle(IrExpression)! {
        return switch (expr) {
            .Reference(pointer) => blk: {
                const span = _.getExpressionSpan(pointer);
                const ptr_inner = try _.resolveTypeInner(lowerer, pointer);
                switch (ptr_inner) {
                    .Pointer { base } => {
                        if (typeContainsAtomic(base, &_.module.types)) {
                            return lowerer.fail(.InvalidAtomicAccess(span));
                        }
                    },
                    else => {},
                }
                break :blk try _.appendExpression(lowerer, .Load { pointer: pointer }, span);
            },
            .Plain(handle) => handle,
        };
    }

    fn ensureTypeExists(*_, inner: TypeInner): Handle(Type)! {
        return try _.module.types.insert(_.allocator, Type.unnamed(inner), Span.UNDEFINED);
    }

    /// Checks that `expr` is a bare predeclared enumerant identifier (no template list, not a global decl).
    fn enumerant(lowerer: *Lowerer, expr: Handle(AstExpression)): EnumerantInfo! {
        const span = _.ast_expressions.getSpan(expr);
        const tei = switch (_.ast_expressions.get(expr)) {
            .Ident(id) => id,
            else => return lowerer.fail(.Other { span: span, message: "expected enumerant identifier" }),
        };
        const ident_name = switch (tei.ident) {
            .Unresolved(n) => n,
            .Local => return lowerer.fail(.Other { span: span, message: "expected predeclared enumerant identifier" }),
        };
        if (_.globals.contains(ident_name)) {
            return lowerer.fail(.Other { span: span, message: "expected predeclared enumerant identifier, found global" });
        }
        if (tei.template_list.items.len > 0) {
            return lowerer.fail(.UnexpectedTemplateList(span));
        }
        return EnumerantInfo{ ident: ident_name, span: span };
    }

    /// Parses the optional `<address_space[, access_mode]>` template list on a `var` declaration.
    fn varAddressSpace(lowerer: *Lowerer, template_list: []const Handle(AstExpression)): AddressSpace! {
        let tl = TemplateListIter.init(Span.UNDEFINED, template_list);
        let addr_space = try tl.maybeAddressSpace(lowerer, &_);
        if (addr_space != null) {
            try tl.maybeAccessMode(lowerer, &addr_space.?, &_);
        }
        try tl.finish(lowerer, &_);
        return addr_space ?? .Handle;
    }

    fn evalConstU32(lowerer: *Lowerer, handle: Handle(IrExpression), span: Span): u32! {
        const lit = _.resolveConstLiteral(handle) ?? return lowerer.fail(.ExpectedConstExprConcreteIntegerScalar(span));
        return switch (lit) {
            .U32(v) => v,
            .I32(v) => if (v >= 0) u32(v) else return lowerer.fail(.ExpectedNonNegative(span)),
            .AbstractInt(v) => if (v >= 0 && v <= i64(std.math.maxInt(u32))) u32(v) else return lowerer.fail(.ExpectedNonNegative(span)),
            .U64(v) => if (v <= u64(std.math.maxInt(u32))) u32(v) else return lowerer.fail(.ExpectedConstExprConcreteIntegerScalar(span)),
            .I64(v) => if (v >= 0 && v <= i64(std.math.maxInt(u32))) u32(v) else return lowerer.fail(.ExpectedNonNegative(span)),
            else => lowerer.fail(.ExpectedConstExprConcreteIntegerScalar(span)),
        };
    }

    fn evalConstI32(lowerer: *Lowerer, handle: Handle(IrExpression), span: Span): i32! {
        const lit = _.resolveConstLiteral(handle) ?? return lowerer.fail(.ExpectedConstExprConcreteIntegerScalar(span));
        return switch (lit) {
            .I32(v) => v,
            .AbstractInt(v) => if (v >= i64(std.math.minInt(i32)) && v <= i64(std.math.maxInt(i32))) i32(v) else return lowerer.fail(.ExpectedConstExprConcreteIntegerScalar(span)),
            .U32(v) => if (v <= u32(std.math.maxInt(i32))) i32(v) else return lowerer.fail(.ExpectedConstExprConcreteIntegerScalar(span)),
            else => lowerer.fail(.ExpectedConstExprConcreteIntegerScalar(span)),
        };
    }

    fn evalConstBool(lowerer: *Lowerer, handle: Handle(IrExpression), span: Span): bool! {
        const lit = _.resolveConstLiteral(handle) ?? return lowerer.fail(.NotBool(span));
        return switch (lit) {
            .Bool(v) => v,
            else => lowerer.fail(.NotBool(span)),
        };
    }

    fn resolveConstLiteral(handle: Handle(IrExpression)): IrLiteral? {
        const arena = _.exprArenaConst();
        return switch (arena.get(handle)) {
            .Literal(lit) => lit,
            .Constant(ch) => blk: {
                const c = _.module.constants.get(ch);
                break :blk switch (_.module.global_expressions.get(c.init)) {
                    .Literal(lit) => lit,
                    else => null,
                };
            },
            .ZeroValue(ty) => switch (_.module.types.get(ty).inner) {
                .Scalar(s) => IrLiteral.zero(s),
                else => null,
            },
            else => null,
        };
    }

    fn gatherComponent(*_, lowerer: *Lowerer, expr: Handle(IrExpression), span: Span): SwizzleComponent! {
        const idx = _.evalConstU32(lowerer, expr, span) catch {
            return lowerer.fail(.InvalidGatherComponent(span));
        };
        return switch (idx) {
            0 => .X,
            1 => .Y,
            2 => .Z,
            3 => .W,
            else => lowerer.fail(.InvalidGatherComponent(span)),
        };
    }

    fn typeToString(ty: Handle(Type)): string {
        const t = _.module.types.get(ty);
        if (t_name := t.name) return t_name;
        return formatTypeInnerWgsl(_.allocator, t.inner, &_.module.types) catch "<type>";
    }

    fn typeResolutionToString(res: TypeResolution): string {
        return switch (res) {
            .Handle(h) => _.typeToString(h),
            .Value(inner) => formatTypeInnerWgsl(_.allocator, inner, &_.module.types) catch "<type>",
        };
    }

    fn typesEqual(*_, a: TypeResolution, b: TypeResolution): bool {
        return a.eql(b, &_.module.types);
    }
}

/// Returns true if `ty` is or recursively contains an `Atomic` type.
pub fn typeContainsAtomic(ty: Handle(Type), types: *const UniqueArena(Type)): bool {
    return switch (types.get(ty).inner) {
        .Atomic => true,
        .Array { base } => typeContainsAtomic(base, types),
        .Struct { members } => blk: {
            for (m of members) {
                if (typeContainsAtomic(m.ty, types)) break :blk true;
            }
            break :blk false;
        },
        else => false,
    };
}

/// Returns true if `inner` is a constructible WGSL type (WGSL §6.1.2).
pub fn isTypeConstructible(inner: TypeInner, types: *const UniqueArena(Type)): bool {
    return switch (inner) {
        .Scalar | .Vector | .Matrix | .CooperativeMatrix => true,
        .Array { base, size } => switch (size) {
            .Constant => isTypeConstructible(types.get(base).inner, types),
            .Pending | .Dynamic => false,
        },
        .Struct { members } => blk: {
            for (m of members) {
                if (!isTypeConstructible(types.get(m.ty).inner, types)) break :blk false;
            }
            break :blk true;
        },
        else => false,
    };
}

/// Returns true if `inner` is an abstract type (or an array whose leaf element type is abstract).
pub fn isTypeAbstract(inner: TypeInner, types: *const UniqueArena(Type)): bool {
    return switch (inner) {
        .Scalar(s) => s.isAbstract(),
        .Vector { scalar } => scalar.isAbstract(),
        .Matrix { scalar } => scalar.isAbstract(),
        .Array { base } => isTypeAbstract(types.get(base).inner, types),
        else => false,
    };
}

// ============================================================================
// TemplateListIter (Ported from template_list.rs)
// ============================================================================

pub struct TypeWithSpan {
    ty: Handle(Type),
    span: Span,
}

pub struct ScalarWithSpan {
    scalar: Scalar,
    span: Span,
}

/// Iterator over WGSL `<...>` template parameter lists for `vec`, `mat`, `array`,
/// `ptr`, `atomic`, textures, `binding_array`, `ray_query`, `acceleration_structure`,
/// and cooperative matrices.
/// Mirrors `naga::front::wgsl::lower::template_list::TemplateListIter`.
pub struct TemplateListIter {
    ident_span: Span,
    items: []const Handle(AstExpression),
    cursor: usize = 0,

    static fn init(ident_span: Span, items: []const Handle(AstExpression)): TemplateListIter {
        return TemplateListIter{ ident_span: ident_span, items: items, cursor: 0 };
    }

    fn hasNext(): bool { return _.cursor < _.items.len; }
    fn remaining(): usize { return _.items.len - _.cursor; }

    fn finish(lowerer: *Lowerer, ctx: *const ExpressionContext): void! {
        if (_.cursor < _.items.len) {
            const extra_span = ctx.ast_expressions.getSpan(_.items[_.cursor]);
            return lowerer.fail(.WrongTemplateArgumentCount {
                span: extra_span, expected: ArgCountRange.exact(u32(_.cursor)), found: u32(_.items.len),
            });
        }
    }

    fn expectNext(*_, lowerer: *Lowerer): Handle(AstExpression)! {
        if (_.cursor < _.items.len) {
            const expr = _.items[_.cursor];
            _.cursor += 1;
            return expr;
        }
        return lowerer.fail(.WrongTemplateArgumentCount {
            span: _.ident_span, expected: ArgCountRange.exact(u32(_.cursor + 1)), found: u32(_.items.len),
        });
    }

    fn ty(*_, lowerer: *Lowerer, ctx: *ExpressionContext): Handle(Type)! {
        const expr = try _.expectNext(lowerer);
        return try lowerer.typeExpression(expr, ctx);
    }

    fn tyWithSpan(*_, lowerer: *Lowerer, ctx: *ExpressionContext): TypeWithSpan! {
        const expr = try _.expectNext(lowerer);
        const span = ctx.ast_expressions.getSpan(expr);
        const handle = try lowerer.typeExpression(expr, ctx);
        return TypeWithSpan{ ty: handle, span: span };
    }

    fn scalarTy(*_, lowerer: *Lowerer, ctx: *ExpressionContext): ScalarWithSpan! {
        const expr = try _.expectNext(lowerer);
        const handle = try lowerer.typeExpression(expr, ctx);
        const span = ctx.ast_expressions.getSpan(expr);
        return switch (ctx.module.types.get(handle).inner) {
            .Scalar(s) => ScalarWithSpan{ scalar: s, span: span },
            else => lowerer.fail(.UnknownScalarType(span)),
        };
    }

    fn maybeArraySize(*_, lowerer: *Lowerer, ctx: *ExpressionContext): ArraySize! {
        if (_.cursor < _.items.len) {
            const expr = _.items[_.cursor];
            _.cursor += 1;
            return try lowerer.arraySize(expr, ctx);
        }
        return .Dynamic;
    }

    fn addressSpace(*_, lowerer: *Lowerer, ctx: *const ExpressionContext): AddressSpace! {
        const expr = try _.expectNext(lowerer);
        const en = try ctx.enumerant(lowerer, expr);
        return switch (mapAddressSpace(en.ident, ctx.enable_extensions)) {
            .Ok(space) => space,
            .Unknown => lowerer.fail(.UnknownAddressSpace(en.span)),
            .MissingExtension(ext) => lowerer.fail(.EnableExtensionNotEnabled {
                kind: .Implemented(ext), span: en.span,
            }),
        };
    }

    fn maybeAddressSpace(*_, lowerer: *Lowerer, ctx: *const ExpressionContext): AddressSpace?! {
        if (_.cursor >= _.items.len) return null;
        const expr = _.items[_.cursor];
        _.cursor += 1;
        const en = try ctx.enumerant(lowerer, expr);
        const space = switch (mapAddressSpace(en.ident, ctx.enable_extensions)) {
            .Ok(sp) => sp,
            .Unknown => return lowerer.fail(.UnknownAddressSpace(en.span)),
            .MissingExtension(ext) => return lowerer.fail(.EnableExtensionNotEnabled {
                kind: .Implemented(ext), span: en.span,
            }),
        };
        return space;
    }

    fn accessMode(*_, lowerer: *Lowerer, ctx: *const ExpressionContext): StorageAccess! {
        const expr = try _.expectNext(lowerer);
        const en = try ctx.enumerant(lowerer, expr);
        return mapAccessMode(en.ident) ?? return lowerer.fail(.UnknownAccess(en.span));
    }

    fn maybeAccessMode(*_, lowerer: *Lowerer, space: *AddressSpace, ctx: *const ExpressionContext): void! {
        switch (space.*) {
            .Storage => |*st| {
                if (_.cursor < _.items.len) {
                    const expr = _.items[_.cursor];
                    _.cursor += 1;
                    const en = try ctx.enumerant(lowerer, expr);
                    st.access = mapAccessMode(en.ident) ?? return lowerer.fail(.UnknownAccess(en.span));
                } else {
                    st.access = StorageAccess.LOAD;
                }
            },
            else => {},
        }
    }

    fn storageFormat(*_, lowerer: *Lowerer, ctx: *const ExpressionContext): StorageFormat! {
        const expr = try _.expectNext(lowerer);
        const en = try ctx.enumerant(lowerer, expr);
        return mapStorageFormat(en.ident) ?? return lowerer.fail(.UnknownStorageFormat(en.span));
    }

    fn maybeVertexReturn(*_, lowerer: *Lowerer, ctx: *const ExpressionContext): bool! {
        if (_.cursor >= _.items.len) return false;
        const expr = _.items[_.cursor];
        _.cursor += 1;
        const en = try ctx.enumerant(lowerer, expr);
        return switch (mapRayFlag(en.ident, ctx.enable_extensions)) {
            .Ok => true,
            .Unknown => lowerer.fail(.UnknownRayFlag(en.span)),
            .MissingExtension(ext) => lowerer.fail(.EnableExtensionNotEnabled {
                kind: .Implemented(ext), span: en.span,
            }),
        };
    }

    fn cooperativeRole(*_, lowerer: *Lowerer, ctx: *const ExpressionContext): CooperativeRole! {
        const expr = try _.expectNext(lowerer);
        const en = try ctx.enumerant(lowerer, expr);
        return mapCooperativeRole(en.ident) ?? return lowerer.fail(.Other {
            span: en.span, message: "unknown cooperative matrix role",
        });
    }
}

// ============================================================================
// Dependency Ordering & Cycle Detection
// ============================================================================

enum VisitState: u8 {
    Unvisited = 0,
    Visiting = 1,
    Visited = 2,
}

/// Topologically ordered list of `Handle(GlobalDecl)` for lowering.
pub struct DeclOrder {
    order: ManagedVec<Handle(GlobalDecl)> = ManagedVec<Handle(GlobalDecl)>.init(std.heap.page_allocator),

    static fn init(): DeclOrder { return DeclOrder{ order: ManagedVec<Handle(GlobalDecl)>.init(std.heap.page_allocator) }; }
    fn deinit(*_, allocator: std.mem.Allocator) { * = allocator; _.order.deinit(); }

    /// Builds a dependency-respecting topological order of `tu.decls`, detecting
    /// redefinitions, direct recursion, and cyclic declaration chains.
    static fn build(allocator: std.mem.Allocator, lowerer: *Lowerer, tu: *const TranslationUnit): DeclOrder! {
        const count = tu.decls.len();
        let result = DeclOrder.init();
        result.order.alloc = allocator;
        errdefer result.deinit(allocator);
        if (count == 0) return result;

        let decl_names = try unsafe { allocator.alloc(string?, count) };
        defer { unsafe { allocator.free(decl_names); } }
        let decl_spans = try unsafe { allocator.alloc(Span, count) };
        defer { unsafe { allocator.free(decl_spans); } }

        let i: usize = 0;
        while (i < count) {
            const h = Handle(GlobalDecl).fromUsize(i);
            const d = tu.decls.get(h);
            if (id := d.ident()) {
                let prev_i: usize = 0;
                while (prev_i < i) {
                    if (prev_name := decl_names[prev_i]) {
                        if (std.mem.eql(u8, prev_name, id.name)) {
                            return lowerer.fail(.Redefinition { previous: decl_spans[prev_i], current: id.span });
                        }
                    }
                    prev_i += 1;
                }
                decl_names[i] = id.name;
                decl_spans[i] = id.span;
            } else {
                decl_names[i] = null;
                decl_spans[i] = tu.decls.getSpan(h);
            }
            i += 1;
        }

        let states = try unsafe { allocator.alloc(VisitState, count) };
        defer { unsafe { allocator.free(states); } }
        @memset(states, .Unvisited);

        let idx: usize = 0;
        while (idx < count) {
            if (states[idx] == .Unvisited) {
                try visitDeclDfs(allocator, lowerer, tu, idx, decl_names, decl_spans, states, &result.order);
            }
            idx += 1;
        }
        return result;
    }
}

fn findDeclByName(decl_names: []const (string?), target: string): usize? {
    let i: usize = 0;
    while (i < decl_names.len) {
        if (n := decl_names[i]) {
            if (std.mem.eql(u8, n, target)) return i;
        }
        i += 1;
    }
    return null;
}

fn visitDeclDfs(
    allocator: std.mem.Allocator, lowerer: *Lowerer, tu: *const TranslationUnit,
    idx: usize, decl_names: []const (string?), decl_spans: []const Span,
    states: []VisitState, out_order: *ManagedVec<Handle(GlobalDecl)>,
): void! {
    states[idx] = .Visiting;
    const handle = Handle(GlobalDecl).fromUsize(idx);
    const decl = tu.decls.get(handle);
    for (dep of decl.dependencies.slice()) {
        if (dep_idx := findDeclByName(decl_names, dep.ident)) {
            if (dep_idx == idx) {
                return lowerer.fail(.RecursiveDeclaration { ident: decl_spans[idx], usage: dep.usage });
            }
            if (states[dep_idx] == .Visiting) {
                return lowerer.fail(.RecursiveDeclaration { ident: decl_spans[dep_idx], usage: dep.usage });
            }
            if (states[dep_idx] == .Unvisited) {
                try visitDeclDfs(allocator, lowerer, tu, dep_idx, decl_names, decl_spans, states, out_order);
            }
        }
    }
    states[idx] = .Visited;
    try out_order.push(handle);
}

// ============================================================================
// Helper Return Structs
// ============================================================================

pub struct TypeAndInitResult {
    ty: Handle(Type),
    init: Handle(IrExpression)?,
}

pub struct ConstU32Result {
    value: u32,
    span: Span,
}

pub struct WorkgroupSizeResult {
    size: [3]u32,
    overrides: ([3](Handle(IrExpression)?))?,
}

pub struct FunctionSignatureResult {
    function: IrFunction,
    local_table: LocalDeclMap,
    named_expressions: NamedExprSpanMap,
    local_expression_kind_tracker: ExpressionKindTracker,
}

// ============================================================================
// Lowerer (Core WGSL AST -> Naga IR Module Lowerer)
// ============================================================================

/// Translates a parsed WGSL `TranslationUnit` into a Naga IR `Module`.
/// Mirrors `naga::front::wgsl::lower::Lowerer`.
pub struct Lowerer {
    allocator: std.mem.Allocator,
    last_error: WgslError? = null,
    expr_hook: ExprHookFn? = null,
    block_hook: BlockHookFn? = null,
    try_auto_conv_hook: TryAutoConvHookFn? = null,
    concretize_hook: ConcretizeHookFn? = null,
    construct_hook: ConstructHookFn? = null,
    leaf_scalar_conv_hook: LeafScalarConvHookFn? = null,
    consensus_hook: ConsensusHookFn? = null,
    convert_slice_leaf_hook: ConvertSliceLeafHookFn? = null,

    static fn init(allocator: std.mem.Allocator): Lowerer {
        return Lowerer{ allocator: allocator, last_error: null };
    }

    fn deinit(*_) { _.last_error = null; }

    fn fail(*_, err_val: WgslError): LowerErr {
        _.last_error = err_val;
        return error.LowerFailed;
    }

    fn takeError(*_): WgslError? {
        const prev = _.last_error;
        _.last_error = null;
        return prev;
    }

    fn dispatchExpression(*_, expr: Handle(AstExpression), ctx: *ExpressionContext, allow_abstract: bool): Handle(IrExpression)! {
        if (hook := _.expr_hook) return try hook(_, expr, ctx, allow_abstract);
        return try _.evalConstAstExprFallback(expr, ctx, allow_abstract);
    }

    fn dispatchTryAutoConversions(
        *_, ctx: *ExpressionContext, expr: Handle(IrExpression), goal_ty: TypeResolution, goal_span: Span,
    ): Handle(IrExpression)! {
        if (hook := _.try_auto_conv_hook) return try hook(_, ctx, expr, goal_ty, goal_span);
        const expr_res = try ctx.resolveType(_, expr);
        if (ctx.typesEqual(expr_res, goal_ty)) return expr;
        const expr_inner = expr_res.innerWith(&ctx.module.types);
        const goal_inner = goal_ty.innerWith(&ctx.module.types);
        if (isTypeAbstract(expr_inner, &ctx.module.types)) {
            if (gs := goal_inner.scalar()) {
                return try ctx.appendExpression(_, .As { expr: expr, target: gs }, ctx.getExpressionSpan(expr));
            }
        }
        return _.fail(.TypeMismatch(TypeMismatchError{
            span: goal_span, expected: ctx.typeResolutionToString(goal_ty), got: ctx.typeResolutionToString(expr_res),
        }));
    }

    fn dispatchConcretize(*_, ctx: *ExpressionContext, expr: Handle(IrExpression)): Handle(IrExpression)! {
        if (hook := _.concretize_hook) return try hook(_, ctx, expr);
        const inner = try ctx.resolveTypeInner(_, expr);
        if (sc := inner.scalar()) {
            if (sc.kind == .AbstractInt) {
                return try ctx.appendExpression(_, .As { expr: expr, target: Scalar.I32 }, ctx.getExpressionSpan(expr));
            }
            if (sc.kind == .AbstractFloat) {
                return try ctx.appendExpression(_, .As { expr: expr, target: Scalar.F32 }, ctx.getExpressionSpan(expr));
            }
        }
        return expr;
    }

    fn dispatchConstruct(
        *_, span: Span, constructor: ConstructorKind, ty_span: Span,
        components: []const Handle(AstExpression), ctx: *ExpressionContext,
    ): Handle(IrExpression)! {
        if (hook := _.construct_hook) return try hook(_, span, constructor, ty_span, components, ctx);
        return _.fail(.Internal("constructor hook not registered"));
    }

    fn dispatchLeafScalarConv(
        *_, ctx: *ExpressionContext, expr: Handle(IrExpression), goal_scalar: Scalar, goal_span: Span,
    ): Handle(IrExpression)! {
        if (hook := _.leaf_scalar_conv_hook) return try hook(_, ctx, expr, goal_scalar, goal_span);
        const inner = try ctx.resolveTypeInner(_, expr);
        if (sc := inner.scalar()) {
            if (sc.eql(goal_scalar)) return expr;
            if (sc.isAbstract()) {
                return try ctx.appendExpression(_, .As { expr: expr, target: goal_scalar }, ctx.getExpressionSpan(expr));
            }
        }
        return _.fail(.AutoConversionLeafScalar(AutoConversionLeafScalarError{
            dest_span: goal_span, dest_scalar: scalarToWgsl(goal_scalar),
            source_span: ctx.getExpressionSpan(expr),
            source_type: ctx.typeResolutionToString(try ctx.resolveType(_, expr)),
        }));
    }

    fn dispatchConsensus(ctx: *ExpressionContext, base: Scalar?, components: []const Handle(IrExpression)): Scalar? {
        if (hook := _.consensus_hook) return hook(ctx, base, components);
        if (components.len == 0) return base;
        const first_inner = ctx.activeTypifierConst().get(components[0]).innerWith(&ctx.module.types);
        return base ?? first_inner.scalar();
    }

    fn dispatchConvertSliceLeaf(*_, ctx: *ExpressionContext, exprs: []Handle(IrExpression), goal: Scalar): void! {
        if (hook := _.convert_slice_leaf_hook) {
            try hook(_, ctx, exprs, goal);
            return;
        }
        let e_ptr = exprs.ptr;
        let ei: usize = 0;
        while (ei < exprs.len) {
            const inner = try ctx.resolveTypeInner(_, e_ptr[ei]);
            if (sc := inner.scalar()) {
                if (!sc.eql(goal)) {
                    e_ptr[ei] = try ctx.appendExpression(_, .As { expr: e_ptr[ei], target: goal }, ctx.getExpressionSpan(e_ptr[ei]));
                }
            }
            ei += 1;
        }
    }

    // ------------------------------------------------------------------------
    // Top-Level Module Lowering
    // ------------------------------------------------------------------------

    /// Lowers a complete WGSL `TranslationUnit` into a Naga IR `Module`.
    /// Mirrors `naga::front::wgsl::lower::Lowerer::lower`.
    fn lowerModule(*_, tu: *const TranslationUnit): IrModule! {
        let module = IrModule.init();
        errdefer module.deinit(_.allocator);

        let df_i: usize = 0;
        while (df_i < tu.diagnostic_filters.len()) {
            const h = Handle(DiagnosticFilterNode).fromUsize(df_i);
            * = try module.diagnostic_filters.append(
                _.allocator, tu.diagnostic_filters.get(h), tu.diagnostic_filters.getSpan(h),
            );
            df_i += 1;
        }
        module.diagnostic_filter_leaf = tu.diagnostic_filter_leaf;

        let globals = GlobalDeclMap.init();
        defer globals.deinit(_.allocator);
        let const_typifier = Typifier.init();
        defer const_typifier.deinit(_.allocator);
        let layouter = Layouter.init();
        defer layouter.deinit(_.allocator);
        let global_tracker = ExpressionKindTracker.init();
        defer global_tracker.deinit(_.allocator);

        let ctx = GlobalContext{
            allocator: _.allocator, enable_extensions: tu.enable_extensions,
            ast_expressions: &tu.expressions, globals: &globals, module: &module,
            const_typifier: &const_typifier, layouter: &layouter,
            global_expression_kind_tracker: &global_tracker,
        };

        let decl_order = try DeclOrder.build(_.allocator, _, tu);
        defer decl_order.deinit(_.allocator);

        for (decl_handle of decl_order.order.items) {
            const span = tu.decls.getSpan(decl_handle);
            const decl = tu.decls.get(decl_handle);
            try _.lowerGlobalDecl(&decl, span, &ctx);
        }
        return module;
    }

    /// Lowers a single module-scope `GlobalDecl`.
    fn lowerGlobalDecl(*_, decl: *const GlobalDecl, span: Span, ctx: *GlobalContext): void! {
        switch (decl.kind) {
            .Fn(f) => {
                const lowered = try _.lowerFunction(&f, span, ctx);
                try ctx.putGlobal(f.name.name, lowered);
            },
            .Var(v) => {
                const handle = try _.lowerGlobalVar(&v, span, ctx);
                try ctx.putGlobal(v.name.name, .Var(handle));
            },
            .Const(c) => {
                const handle = try _.lowerGlobalConst(&c, span, ctx);
                try ctx.putGlobal(c.name.name, .Const(handle));
            },
            .Override(o) => {
                const handle = try _.lowerGlobalOverride(&o, span, ctx);
                try ctx.putGlobal(o.name.name, .Override(handle));
            },
            .Struct(s) => {
                const handle = try _.lowerStruct(&s, span, ctx);
                try ctx.putGlobal(s.name.name, .Type(handle));
            },
            .Type(alias) => {
                const handle = try _.lowerTypeAlias(&alias, ctx);
                try ctx.putGlobal(alias.name.name, .Type(handle));
            },
            .ConstAssert(condition) => {
                try _.lowerConstAssert(condition, ctx);
            },
        }
    }

    fn lowerGlobalVar(*_, v: *const AstGlobalVariable, span: Span, ctx: *GlobalContext): Handle(IrGlobalVariable)! {
        let const_ctx = ctx.asConst();
        let explicit_ty: Handle(Type)? = null;
        if (ast_ty := v.ty) explicit_ty = try _.resolveAstType(&ast_ty, &const_ctx);

        let ov_ctx = ctx.asOverride();
        const ti = try _.typeAndInit(v.name, v.init, explicit_ty, .Concretize, &ov_ctx);

        let res_binding: IrResourceBinding? = null;
        if (b := v.binding) res_binding = try _.lowerResourceBinding(&b, ctx);
        const space = try const_ctx.varAddressSpace(_, v.template_list.items);

        return try ctx.module.global_variables.append(ctx.allocator, IrGlobalVariable{
            name: v.name.name, space: space, binding: res_binding,
            ty: ti.ty, init: ti.init, memory_decorations: v.memory_decorations,
        }, span);
    }

    fn lowerGlobalConst(*_, c: *const AstConst, span: Span, ctx: *GlobalContext): Handle(IrConstant)! {
        let ectx = ctx.asConst();
        let explicit_ty: Handle(Type)? = null;
        if (ast_ty := c.ty) explicit_ty = try _.resolveAstType(&ast_ty, &ectx);
        const ti = try _.typeAndInit(c.name, c.init, explicit_ty, .Allow, &ectx);
        const init_expr = ti.init ?? return _.fail(.Internal("global const missing initializer"));
        return try ctx.module.constants.append(ctx.allocator, IrConstant{
            name: c.name.name, ty: ti.ty, init: init_expr,
        }, span);
    }

    fn lowerGlobalOverride(*_, o: *const AstOverride, span: Span, ctx: *GlobalContext): Handle(IrOverride)! {
        let const_ctx = ctx.asConst();
        let explicit_ty: Handle(Type)? = null;
        if (ast_ty := o.ty) explicit_ty = try _.resolveAstType(&ast_ty, &const_ctx);

        let ov_ctx = ctx.asOverride();
        const ti = try _.typeAndInit(o.name, o.init, explicit_ty, .Concretize, &ov_ctx);

        let id_val: u16? = null;
        if (id_expr := o.id) {
            const c = try _.constU32(id_expr, &const_ctx);
            if (c.value > u32(std.math.maxInt(u16))) return _.fail(.PipelineConstantIDValue(c.span));
            id_val = u16(c.value);
        }
        return try ctx.module.overrides.append(ctx.allocator, IrOverride{
            name: o.name.name, id: id_val, ty: ti.ty, init: ti.init,
        }, span);
    }

    fn lowerTypeAlias(*_, alias: *const AstTypeAlias, ctx: *GlobalContext): Handle(Type)! {
        let const_ctx = ctx.asConst();
        return try _.resolveNamedAstType(&alias.ty, alias.name.name, &const_ctx);
    }

    fn lowerConstAssert(*_, condition: Handle(AstExpression), ctx: *GlobalContext): void! {
        let const_ctx = ctx.asConst();
        const cond_expr = try _.dispatchExpression(condition, &const_ctx, false);
        const cond_span = const_ctx.getExpressionSpan(cond_expr);
        if (!try const_ctx.evalConstBool(_, cond_expr, cond_span)) {
            return _.fail(.ConstAssertFailed(cond_span));
        }
    }

    /// Obtains the (inferred or explicit) type and automatically converted/concretized initializer.
    /// Mirrors `naga::front::wgsl::lower::Lowerer::type_and_init`.
    fn typeAndInit(
        *_, decl_name: Ident, init_expr: Handle(AstExpression)?, explicit_ty: Handle(Type)?,
        abstract_rule: AbstractRule, ectx: *ExpressionContext,
    ): TypeAndInitResult! {
        if (init_ast := init_expr) {
            if (exp_ty := explicit_ty) {
                const lowered_init = try _.dispatchExpression(init_ast, ectx, true);
                const ty_res = TypeResolution.Handle(exp_ty);
                const converted = _.dispatchTryAutoConversions(ectx, lowered_init, ty_res, decl_name.span) catch |e| {
                    if (last := _.last_error) {
                        switch (last) {
                            .AutoConversion(ac) => {
                                _.last_error = .InitializationTypeMismatch {
                                    name: decl_name.span, expected: ac.dest_type, got: ac.source_type,
                                };
                            },
                            .TypeMismatch(tm) => {
                                _.last_error = .InitializationTypeMismatch {
                                    name: decl_name.span, expected: tm.expected, got: tm.got,
                                };
                            },
                            else => {},
                        }
                    }
                    return e;
                };
                return TypeAndInitResult{ ty: exp_ty, init: converted };
            }

            let lowered_init = try _.dispatchExpression(init_ast, ectx, true);
            if (abstract_rule == .Concretize) {
                lowered_init = try _.dispatchConcretize(ectx, lowered_init);
            }
            const inferred_ty = try ectx.registerType(_, lowered_init);
            return TypeAndInitResult{ ty: inferred_ty, init: lowered_init };
        }
        if (exp_ty := explicit_ty) return TypeAndInitResult{ ty: exp_ty, init: null };
        return _.fail(.DeclMissingTypeAndInit(decl_name.span));
    }

    // ------------------------------------------------------------------------
    // Function Signature & Entry Point Lowering
    // ------------------------------------------------------------------------

    fn lowerFunctionSignature(*_, f: *const AstFunction, ctx: *GlobalContext): FunctionSignatureResult! {
        let local_table = LocalDeclMap.init();
        errdefer local_table.deinit(ctx.allocator);
        let named_expressions = NamedExprSpanMap.init();
        errdefer named_expressions.deinit(ctx.allocator);
        let local_tracker = ExpressionKindTracker.init();
        errdefer local_tracker.deinit(ctx.allocator);

        let function = IrFunction.init();
        errdefer function.deinit(ctx.allocator);
        function.name = f.name.name;
        function.diagnostic_filter_leaf = f.diagnostic_filter_leaf;

        let const_ctx = ctx.asConst();
        let arg_i: usize = 0;
        while (arg_i < f.arguments.items.len) {
            const arg = f.arguments.items[arg_i];
            const ty = try _.resolveAstType(&arg.ty, &const_ctx);
            const expr = try function.expressions.append(ctx.allocator, .FunctionArgument(u32(arg_i)), arg.name.span);
            try local_table.put(ctx.allocator, arg.handle, .Runtime(.Plain(expr)));
            try named_expressions.put(ctx.allocator, expr, arg.name.name, arg.name.span);
            try local_tracker.insert(ctx.allocator, expr, .FunctionArgument(u32(arg_i)));

            const arg_binding = try _.lowerBinding(arg.binding, ty, ctx);
            try function.arguments.push(IrFunctionArgument{
                name: arg.name.name, ty: ty, binding: arg_binding,
            });
            arg_i += 1;
        }

        if (res := f.result) {
            const res_ty = try _.resolveAstType(&res.ty, &const_ctx);
            const res_binding = try _.lowerBinding(res.binding, res_ty, ctx);
            function.result = IrFunctionResult{ ty: res_ty, binding: res_binding };
        }

        return FunctionSignatureResult{
            function: function, local_table: local_table,
            named_expressions: named_expressions, local_expression_kind_tracker: local_tracker,
        };
    }

    /// Lowers a WGSL function (regular helper function or shader entry point).
    /// Mirrors `naga::front::wgsl::lower::Lowerer::function`.
    fn lowerFunction(*_, f: *const AstFunction, span: Span, ctx: *GlobalContext): LoweredGlobalDecl! {
        let sig = try _.lowerFunctionSignature(f, ctx);
        defer sig.local_table.deinit(ctx.allocator);
        defer sig.named_expressions.deinit(ctx.allocator);
        defer sig.local_expression_kind_tracker.deinit(ctx.allocator);
        errdefer sig.function.deinit(ctx.allocator);

        let typifier = Typifier.init();
        defer typifier.deinit(ctx.allocator);

        let stmt_ctx = StatementContext{
            allocator: ctx.allocator, enable_extensions: ctx.enable_extensions,
            ast_expressions: ctx.ast_expressions, globals: ctx.globals,
            local_table: &sig.local_table, const_typifier: ctx.const_typifier,
            typifier: &typifier, layouter: ctx.layouter, function: &sig.function,
            named_expressions: &sig.named_expressions, module: ctx.module,
            local_expression_kind_tracker: &sig.local_expression_kind_tracker,
            global_expression_kind_tracker: ctx.global_expression_kind_tracker,
        };

        let body = IrBlock.init();
        if (hook := _.block_hook) {
            body = try hook(_, &f.body, false, &stmt_ctx);
        }
        try ensureBlockReturns(ctx.allocator, &body);

        sig.function.body = body;
        try sig.named_expressions.copyToNamedExpressions(ctx.allocator, &sig.function.named_expressions);

        if (entry := f.entry_point) {
            return try _.lowerEntryPoint(f.name.name, &entry, sig.function, ctx);
        }

        const handle = try ctx.module.functions.append(ctx.allocator, sig.function, span);
        const must_use = if (res := f.result) res.must_use else false;
        return .Function { handle: handle, must_use: must_use };
    }

    fn lowerEntryPoint(
        *_, entry_name: string, entry: *const AstEntryPoint,
        function: IrFunction, ctx: *GlobalContext,
    ): LoweredGlobalDecl! {
        const wg = try _.lowerWorkgroupSize(entry.workgroup_size, ctx);

        let mesh_info: MeshStageInfo? = null;
        if (mesh_ident := entry.mesh_output_variable) {
            const gv = try _.lookupGlobalVarByIdent(mesh_ident, ctx);
            mesh_info = analyzeMeshShaderInfo(ctx.module, gv);
        }
        let task_payload: Handle(IrGlobalVariable)? = null;
        if (tp_ident := entry.task_payload) task_payload = try _.lookupGlobalVarByIdent(tp_ident, ctx);
        let incoming_ray_payload: Handle(IrGlobalVariable)? = null;
        if (rp_ident := entry.ray_incoming_payload) incoming_ray_payload = try _.lookupGlobalVarByIdent(rp_ident, ctx);

        try ctx.module.entry_points.push(IrEntryPoint{
            name: entry_name, stage: entry.stage, early_depth_test: entry.early_depth_test,
            workgroup_size: wg.size, workgroup_size_overrides: wg.overrides,
            function: function, mesh_info: mesh_info, task_payload: task_payload,
            incoming_ray_payload: incoming_ray_payload,
        });
        return .EntryPoint(ctx.module.entry_points.items.len - 1);
    }

    fn lowerWorkgroupSize(
        *_, workgroup_size: ([3](Handle(AstExpression)?))?, ctx: *GlobalContext,
    ): WorkgroupSizeResult! {
        const wg = workgroup_size ?? return WorkgroupSizeResult{ size: [0, 0, 0], overrides: null };
        let size_out: [3]u32 = [1, 1, 1];
        let overrides_out: [3](Handle(IrExpression)?) = [null, null, null];
        let has_override: bool = false;

        let const_ctx = ctx.asConst();
        let ov_ctx = ctx.asOverride();
        let i: usize = 0;
        while (i < 3) {
            if (size_expr := wg[i]) {
                const prev_err = _.last_error;
                if (c := _.constU32(size_expr, &const_ctx) catch null) {
                    size_out[i] = c.value;
                } else {
                    const is_override_err = if (le := _.last_error) switch (le) {
                        .ConstantEvaluator { err: ce } => switch (ce) {
                            .OverrideNotResolved | .SubexpressionsAreNotConstant => true,
                            else => false,
                        },
                        else => false,
                    } else false;
                    if (is_override_err) {
                        _.last_error = prev_err;
                        overrides_out[i] = try _.workgroupSizeOverride(size_expr, &ov_ctx);
                        has_override = true;
                    } else {
                        return error.LowerFailed;
                    }
                }
            }
            i += 1;
        }
        return WorkgroupSizeResult{ size: size_out, overrides: if (has_override) overrides_out else null };
    }

    fn workgroupSizeOverride(*_, size_expr: Handle(AstExpression), ctx: *ExpressionContext): Handle(IrExpression)! {
        const span = ctx.ast_expressions.getSpan(size_expr);
        const expr = try _.dispatchExpression(size_expr, ctx, false);
        const inner = try ctx.resolveTypeInner(_, expr);
        const sk = inner.scalarKind() ?? return _.fail(.ExpectedConstExprConcreteIntegerScalar(span));
        if (sk == .Sint || sk == .Uint) return expr;
        return _.fail(.ExpectedConstExprConcreteIntegerScalar(span));
    }

    fn lookupGlobalVarByIdent(*_, ident: Ident, ctx: *const GlobalContext): Handle(IrGlobalVariable)! {
        const decl = ctx.lookupGlobal(ident.name) ?? return _.fail(.UnknownIdent {
            span: ident.span, name: ident.name,
        });
        return switch (decl) {
            .Var(h) => h,
            else => _.fail(.ExpectedGlobalVariable(ident.span)),
        };
    }

    // ------------------------------------------------------------------------
    // Type Lowering & Template Elaboration
    // ------------------------------------------------------------------------

    fn typeExpression(*_, expr: Handle(AstExpression), ctx: *ExpressionContext): Handle(Type)! {
        const span = ctx.ast_expressions.getSpan(expr);
        const tei = switch (ctx.ast_expressions.get(expr)) {
            .Ident(id) => id,
            else => return _.fail(.Other { span: span, message: "expected type expression" }),
        };
        return try _.typeSpecifier(&tei, ctx, null);
    }

    fn typeSpecifier(
        *_, ident: *const TemplateElaboratedIdent, ctx: *ExpressionContext, alias_name: string?,
    ): Handle(Type)! {
        const ident_name = switch (ident.ident) {
            .Unresolved(n) => n,
            .Local => return _.fail(.Other { span: ident.ident_span, message: "local identifier cannot name a type" }),
        };
        let tl = TemplateListIter.init(ident.ident_span, ident.template_list.items);

        if (global := ctx.globals.get(ident_name)) {
            const handle = switch (global) {
                .Type(h) => h,
                else => return _.fail(.Other { span: ident.ident_span, message: "expected type declaration" }),
            };
            try tl.finish(_, ctx);
            return handle;
        }

        const predecl = switch (mapPredeclaredType(ident_name, ctx.enable_extensions)) {
            .Ok(p) => p,
            .Unknown => return _.fail(.UnknownIdent { span: ident.ident_span, name: ident_name }),
            .MissingExtension(ext) => return _.fail(.EnableExtensionNotEnabled {
                kind: .Implemented(ext), span: ident.ident_span,
            }),
        };
        const ty = try _.finalizeType(ctx, predecl, &tl, alias_name);
        try tl.finish(_, ctx);
        return ty;
    }

    fn finalizeType(
        *_, ctx: *ExpressionContext, predecl: WgslPredeclaredType,
        tl: *TemplateListIter, alias_name: string?,
    ): Handle(Type)! {
        let gctx = ctx.asGlobal();
        return switch (predecl) {
            .TypeInner(ty_inner) => blk: {
                switch (ty_inner) {
                    .Image { class: img_cls } => {
                        if (img_cls == .External) {
                            try ensureExternalTextureSpecialTypes(ctx.allocator, ctx.module);
                        }
                    },
                    else => {},
                }
                break :blk try gctx.ensureTypeExists(alias_name, ty_inner);
            },
            .RayDesc => try generateRayDescType(ctx.allocator, ctx.module),
            .RayIntersection => try generateRayIntersectionType(ctx.allocator, ctx.module),
            .TypeGenerator(gen) => blk: {
                const ty_inner = try _.finalizeTypeGenerator(ctx, gen, tl);
                break :blk try gctx.ensureTypeExists(alias_name, ty_inner);
            },
        };
    }

    fn finalizeTypeGenerator(*_, ctx: *ExpressionContext, gen: TypeGenerator, tl: *TemplateListIter): TypeInner! {
        return switch (gen) {
            .Vector { size } => blk: {
                const sc = try tl.scalarTy(_, ctx);
                break :blk .Vector { size: size, scalar: sc.scalar };
            },
            .Matrix { columns, rows } => blk: {
                const sc = try tl.scalarTy(_, ctx);
                if (sc.scalar.kind != .Float) {
                    return _.fail(.BadMatrixScalarKind { span: sc.span, scalar: sc.scalar });
                }
                break :blk .Matrix { columns: columns, rows: rows, scalar: sc.scalar };
            },
            .Array => blk: {
                const base = try tl.ty(_, ctx);
                const size = try tl.maybeArraySize(_, ctx);
                try _.updateLayouter(ctx.layouter, ctx.module, ctx.allocator, null);
                const stride = ctx.layouter.get(base).toStride();
                break :blk .Array { base: base, size: size, stride: stride };
            },
            .Atomic => blk: {
                const sc = try tl.scalarTy(_, ctx);
                break :blk .Atomic(sc.scalar);
            },
            .Pointer => blk: {
                let space = try tl.addressSpace(_, ctx);
                const base = try tl.ty(_, ctx);
                try tl.maybeAccessMode(_, &space, ctx);
                break :blk .Pointer { base: base, space: space };
            },
            .SampledTexture { dim, arrayed, multi } => blk: {
                const sc = try tl.scalarTy(_, ctx);
                if (sc.scalar.width != 4) {
                    return _.fail(.BadTextureSampleType { span: sc.span, scalar: sc.scalar });
                }
                break :blk .Image {
                    dim: dim, arrayed: arrayed, class: .Sampled { kind: sc.scalar.kind, multi: multi },
                };
            },
            .StorageTexture { dim, arrayed } => blk: {
                const format = try tl.storageFormat(_, ctx);
                const access = try tl.accessMode(_, ctx);
                break :blk .Image {
                    dim: dim, arrayed: arrayed, class: .Storage { format: format, access: access },
                };
            },
            .BindingArray => blk: {
                const base = try tl.ty(_, ctx);
                const size = try tl.maybeArraySize(_, ctx);
                break :blk .BindingArray { base: base, size: size };
            },
            .AccelerationStructure => .AccelerationStructure { vertex_return: try tl.maybeVertexReturn(_, ctx) },
            .RayQuery => .RayQuery { vertex_return: try tl.maybeVertexReturn(_, ctx) },
            .HitObject => .HitObject,
            .CooperativeMatrix { columns, rows } => blk: {
                const tws = try tl.tyWithSpan(_, ctx);
                const sc = switch (ctx.module.types.get(tws.ty).inner) {
                    .Scalar(s) => s,
                    else => return _.fail(.Other { span: tws.span, message: "unsupported cooperative matrix scalar" }),
                };
                const role = try tl.cooperativeRole(_, ctx);
                break :blk .CooperativeMatrix { columns: columns, rows: rows, scalar: sc, role: role };
            },
        };
    }

    fn resolveNamedAstType(*_, ident: *const TemplateElaboratedIdent, alias_name: string, ctx: *ExpressionContext): Handle(Type)! {
        return try _.typeSpecifier(ident, ctx, alias_name);
    }

    fn resolveAstType(*_, ident: *const TemplateElaboratedIdent, ctx: *ExpressionContext): Handle(Type)! {
        return try _.typeSpecifier(ident, ctx, null);
    }

    // ------------------------------------------------------------------------
    // Struct Layout, Alignment, Size & Offset Lowering
    // ------------------------------------------------------------------------

    fn updateLayouter(
        *_, layouter: *Layouter, module: *const IrModule,
        allocator: std.mem.Allocator, member_span: Span?,
    ): void! {
        layouter.update(allocator, &module.types) catch {
            if (lerr := layouter.last_error) {
                if (ms := member_span) return _.fail(.StructMemberTooLarge(ms));
                return _.fail(.Other {
                    span: module.types.getSpan(lerr.ty),
                    message: "type layout size exceeds maximum allowed size",
                });
            }
            return _.fail(.Internal("layouter update failed"));
        };
    }

    /// Lowers a WGSL `struct` declaration, computing WGSL §4.3.7 alignments, sizes, offsets, and bindings.
    /// Mirrors `naga::front::wgsl::lower::Lowerer::struct`.
    fn lowerStruct(*_, s: *const AstStruct, span: Span, ctx: *GlobalContext): Handle(Type)! {
        let offset: u32 = 0;
        let struct_alignment = Alignment.ONE;
        let members = try unsafe { ctx.allocator.alloc(IrStructMember, s.members.items.len) };
        errdefer { unsafe { ctx.allocator.free(members); } }

        let const_ctx = ctx.asConst();
        let i: usize = 0;
        while (i < s.members.items.len) {
            const member = s.members.items[i];
            const ty = try _.resolveAstType(&member.ty, &const_ctx);
            try _.updateLayouter(ctx.layouter, ctx.module, ctx.allocator, member.name.span);

            const layout = ctx.layouter.get(ty);
            let member_size: u32 = layout.size;
            if (size_expr := member.size) {
                const c = try _.constU32(size_expr, &const_ctx);
                switch (ctx.module.types.get(ty).inner) {
                    .Array { size: arr_sz } => switch (arr_sz) {
                        .Dynamic | .Pending => return _.fail(.SizeAttributeRequiresFixedFootprint(c.span)),
                        .Constant => {},
                    },
                    else => {},
                }
                if (c.value < layout.size) {
                    return _.fail(.SizeAttributeTooLow { span: c.span, min_size: layout.size });
                }
                member_size = c.value;
            }

            let member_alignment = layout.alignment;
            if (align_expr := member.align) {
                const c = try _.constU32(align_expr, &const_ctx);
                const parsed_align = Alignment.new(c.value) ?? return _.fail(.NonPowerOfTwoAlignAttribute(c.span));
                if (parsed_align.get() < layout.alignment.get()) {
                    return _.fail(.AlignAttributeTooLow { span: c.span, min_align: layout.alignment });
                }
                member_alignment = parsed_align;
            }

            const member_binding = try _.lowerBinding(member.binding, ty, ctx);
            offset = member_alignment.roundUp(offset);
            struct_alignment = struct_alignment.max(member_alignment);

            members[i] = IrStructMember{
                name: member.name.name, ty: ty, binding: member_binding, offset: offset,
            };

            const next_offset = std.math.add(u32, offset, member_size) catch {
                return _.fail(.StructMemberTooLarge(member.name.span));
            };
            if (next_offset > MAX_TYPE_SIZE) return _.fail(.StructMemberTooLarge(member.name.span));
            offset = next_offset;
            i += 1;
        }

        const total_size = struct_alignment.roundUp(offset);
        if (total_size > MAX_TYPE_SIZE) {
            return _.fail(.Other { span: span, message: "struct size exceeds maximum allowed type size" });
        }
        return try ctx.module.types.insert(
            ctx.allocator, Type.named(s.name.name, .Struct { members: members, span: total_size }), span,
        );
    }

    // ------------------------------------------------------------------------
    // Constant Integer, Array Size & Binding Lowering
    // ------------------------------------------------------------------------

    fn constU32(*_, expr: Handle(AstExpression), ctx: *ExpressionContext): ConstU32Result! {
        const span = ctx.ast_expressions.getSpan(expr);
        const lowered = try _.dispatchExpression(expr, ctx, false);
        const val = try ctx.evalConstU32(_, lowered, span);
        return ConstU32Result{ value: val, span: span };
    }

    fn constI32(*_, expr: Handle(AstExpression), ctx: *ExpressionContext): i32! {
        const span = ctx.ast_expressions.getSpan(expr);
        const lowered = try _.dispatchExpression(expr, ctx, false);
        return try ctx.evalConstI32(_, lowered, span);
    }

    fn arraySize(*_, expr: Handle(AstExpression), ctx: *ExpressionContext): ArraySize! {
        const span = ctx.ast_expressions.getSpan(expr);
        let const_ctx = ctx.asConst();
        const prev_err = _.last_error;

        if (lowered := _.dispatchExpression(expr, &const_ctx, false) catch null) {
            const len = const_ctx.evalConstU32(_, lowered, span) catch {
                if (le := _.last_error) {
                    switch (le) {
                        .ExpectedNonNegative => { _.last_error = .ExpectedPositiveArrayLength(span); },
                        else => {},
                    }
                }
                return error.LowerFailed;
            };
            if (len == 0) return _.fail(.ExpectedPositiveArrayLength(span));
            return .Constant(len);
        }

        const is_override_err = if (le := _.last_error) switch (le) {
            .ConstantEvaluator { err: ce } => switch (ce) {
                .OverrideNotResolved | .SubexpressionsAreNotConstant => true,
                else => false,
            },
            else => false,
        } else false;
        if (!is_override_err) return error.LowerFailed;

        _.last_error = prev_err;
        let ov_ctx = ctx.asOverride();
        const ov_handle = try _.arraySizeOverride(expr, &ov_ctx, span);
        return .Pending(IrOverride.toRef(ov_handle));
    }

    fn arraySizeOverride(*_, size_expr: Handle(AstExpression), ctx: *ExpressionContext, span: Span): Handle(IrOverride)! {
        const expr = try _.dispatchExpression(size_expr, ctx, false);
        const inner = try ctx.resolveTypeInner(_, expr);
        const sk = inner.scalarKind() ?? return _.fail(.ExpectedConstExprConcreteIntegerScalar(span));
        if (sk != .Sint && sk != .Uint) return _.fail(.ExpectedConstExprConcreteIntegerScalar(span));
        return switch (ctx.module.global_expressions.get(expr)) {
            .Override(h) => h,
            else => blk: {
                const ty = try ctx.registerType(_, expr);
                break :blk try ctx.module.overrides.append(
                    ctx.allocator, IrOverride{ name: null, id: null, ty: ty, init: expr }, span,
                );
            },
        };
    }

    fn lowerResourceBinding(*_, rb: *const AstResourceBinding, ctx: *GlobalContext): IrResourceBinding! {
        let const_ctx = ctx.asConst();
        const g = try _.constU32(rb.group, &const_ctx);
        const b = try _.constU32(rb.binding, &const_ctx);
        return IrResourceBinding.new(g.value, b.value);
    }

    fn lowerBinding(*_, ast_binding: AstBinding?, ty: Handle(Type), ctx: *GlobalContext): IrBinding?! {
        const b = ast_binding ?? return null;
        return switch (b) {
            .BuiltIn(bi) => IrBinding.builtIn(bi),
            .Location { location, interpolation, sampling, blend_src, per_primitive } => blk: {
                let const_ctx = ctx.asConst();
                let lowered_blend_src: u32? = null;
                if (bs_expr := blend_src) {
                    const bs = try _.constU32(bs_expr, &const_ctx);
                    lowered_blend_src = bs.value;
                }
                const loc = try _.constU32(location, &const_ctx);
                let ir_b = IrBinding.Location {
                    location: loc.value, interpolation: interpolation, sampling: sampling,
                    blend_src: lowered_blend_src, per_primitive: per_primitive,
                };
                applyDefaultInterpolation(&ir_b, ctx.module.types.get(ty).inner);
                break :blk ir_b;
            },
        };
    }

    /// Minimal constant AST expression lowerer used when `expr_hook` is not installed.
    fn evalConstAstExprFallback(
        *_, expr: Handle(AstExpression), ctx: *ExpressionContext, allow_abstract: bool,
    ): Handle(IrExpression)! {
        const span = ctx.ast_expressions.getSpan(expr);
        const ir_expr: IrExpression = switch (ctx.ast_expressions.get(expr)) {
            .Literal(lit) => switch (lit) {
                .Bool(b) => .Literal(.Bool(b)),
                .Number(num) => .Literal(num.toIrLiteral()),
            },
            .Ident(tei) => blk: {
                const ident_name = switch (tei.ident) {
                    .Unresolved(n) => n,
                    .Local => return _.fail(.UnexpectedOperationInConstContext(span)),
                };
                const global = ctx.globals.get(ident_name) ?? return _.fail(.UnknownIdent {
                    span: tei.ident_span, name: ident_name,
                });
                break :blk switch (global) {
                    .Const(h) => .Constant(h),
                    .Override(h) => .Override(h),
                    .Var(h) => .GlobalVariable(h),
                    else => return _.fail(.UnexpectedOperationInConstContext(span)),
                };
            },
            .Unary { op, expr: sub } => .Unary { op: op, expr: try _.evalConstAstExprFallback(sub, ctx, true) },
            .Binary { op, left, right } => .Binary {
                op: op,
                left: try _.evalConstAstExprFallback(left, ctx, true),
                right: try _.evalConstAstExprFallback(right, ctx, true),
            },
            else => return _.fail(.UnexpectedOperationInConstContext(span)),
        };

        let result = try ctx.appendExpression(_, ir_expr, span);
        if (!allow_abstract) result = try _.dispatchConcretize(ctx, result);
        return result;
    }
}

// ============================================================================
// Special Types & Mesh Shader Info Helpers
// ============================================================================

/// Populates `SpecialTypes.external_texture_params` and `external_texture_transfer_function`.
pub fn ensureExternalTextureSpecialTypes(allocator: std.mem.Allocator, module: *IrModule): void! {
    if (module.special_types.external_texture_params != null) return;
    const f32_ty = try module.types.insert(allocator, Type.unnamed(.Scalar(Scalar.F32)), Span.UNDEFINED);
    const u32_ty = try module.types.insert(allocator, Type.unnamed(.Scalar(Scalar.U32)), Span.UNDEFINED);
    const vec2u_ty = try module.types.insert(allocator, Type.unnamed(.Vector { size: .Bi, scalar: Scalar.U32 }), Span.UNDEFINED);
    const vec2f_ty = try module.types.insert(allocator, Type.unnamed(.Vector { size: .Bi, scalar: Scalar.F32 }), Span.UNDEFINED);
    const mat3x2f_ty = try module.types.insert(allocator, Type.unnamed(.Matrix { columns: .Tri, rows: .Bi, scalar: Scalar.F32 }), Span.UNDEFINED);
    const mat4x4f_ty = try module.types.insert(allocator, Type.unnamed(.Matrix { columns: .Quad, rows: .Quad, scalar: Scalar.F32 }), Span.UNDEFINED);

    let tf_members = try unsafe { allocator.alloc(IrStructMember, 8) };
    tf_members[0] = IrStructMember{ name: "a", ty: f32_ty, binding: null, offset: 0 };
    tf_members[1] = IrStructMember{ name: "b", ty: f32_ty, binding: null, offset: 4 };
    tf_members[2] = IrStructMember{ name: "g", ty: f32_ty, binding: null, offset: 8 };
    tf_members[3] = IrStructMember{ name: "k", ty: f32_ty, binding: null, offset: 12 };
    tf_members[4] = IrStructMember{ name: "c", ty: f32_ty, binding: null, offset: 16 };
    tf_members[5] = IrStructMember{ name: "d", ty: f32_ty, binding: null, offset: 20 };
    tf_members[6] = IrStructMember{ name: "e", ty: f32_ty, binding: null, offset: 24 };
    tf_members[7] = IrStructMember{ name: "f", ty: f32_ty, binding: null, offset: 28 };
    const tf_ty = try module.types.insert(allocator, Type.named("NagaExternalTextureTransferFn", .Struct { members: tf_members, span: 32 }), Span.UNDEFINED);
    module.special_types.external_texture_transfer_function = tf_ty;

    let params_members = try unsafe { allocator.alloc(IrStructMember, 9) };
    params_members[0] = IrStructMember{ name: "yuv_conversion_matrix", ty: mat4x4f_ty, binding: null, offset: 0 };
    params_members[1] = IrStructMember{ name: "gamut_conversion_matrix", ty: mat4x4f_ty, binding: null, offset: 64 };
    params_members[2] = IrStructMember{ name: "src_tf", ty: tf_ty, binding: null, offset: 128 };
    params_members[3] = IrStructMember{ name: "dst_tf", ty: tf_ty, binding: null, offset: 160 };
    params_members[4] = IrStructMember{ name: "sample_transform", ty: mat3x2f_ty, binding: null, offset: 192 };
    params_members[5] = IrStructMember{ name: "load_transform", ty: mat3x2f_ty, binding: null, offset: 216 };
    params_members[6] = IrStructMember{ name: "size", ty: vec2u_ty, binding: null, offset: 240 };
    params_members[7] = IrStructMember{ name: "num_planes", ty: u32_ty, binding: null, offset: 248 };
    params_members[8] = IrStructMember{ name: "pad", ty: vec2f_ty, binding: null, offset: 256 };
    module.special_types.external_texture_params = try module.types.insert(
        allocator, Type.named("NagaExternalTextureParams", .Struct { members: params_members, span: 272 }), Span.UNDEFINED,
    );
}

/// Analyzes a mesh shader output global variable to extract `MeshStageInfo`.
pub fn analyzeMeshShaderInfo(module: *const IrModule, output_var: Handle(IrGlobalVariable)): MeshStageInfo {
    const gv = module.global_variables.get(output_var);
    let topology = MeshOutputTopology.Triangles;
    let max_vertices: u32 = 0;
    let max_primitives: u32 = 0;
    let vertex_output_type = gv.ty;
    let primitive_output_type = gv.ty;

    switch (module.types.get(gv.ty).inner) {
        .Struct { members } => {
            for (m of members) {
                if (b := m.binding) {
                    switch (b) {
                        .BuiltIn(bi) => switch (bi) {
                            .Vertices => switch (module.types.get(m.ty).inner) {
                                .Array { base, size } => {
                                    vertex_output_type = base;
                                    if (n := size.constantLen()) max_vertices = n;
                                },
                                else => {},
                            },
                            .Primitives => switch (module.types.get(m.ty).inner) {
                                .Array { base, size } => {
                                    primitive_output_type = base;
                                    if (n := size.constantLen()) max_primitives = n;
                                },
                                else => {},
                            },
                            .PointIndex => { topology = .Points; },
                            .LineIndices => { topology = .Lines; },
                            .TriangleIndices => { topology = .Triangles; },
                            else => {},
                        },
                        .Location => {},
                    }
                }
            }
        },
        else => {},
    }

    return MeshStageInfo{
        topology: topology, max_vertices: max_vertices, max_vertices_override: null,
        max_primitives: max_primitives, max_primitives_override: null,
        vertex_output_type: vertex_output_type, primitive_output_type: primitive_output_type,
        output_variable: output_var,
    };
}
