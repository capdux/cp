// GLSL Frontend token stream, program state, expression parser, and HIR-to-IR expression lowerer.
// Ported from `naga-31.0.1/src/front/glsl/{parser/expressions,functions,context}.rs`.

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
    Binding,
    ArraySize,
    StructMember,
} from "./ir_types.cp";
import {
    Expression,
    Constant,
    GlobalVariable,
    LocalVariable,
    Literal,
    UnaryOperator,
    BinaryOperator,
    SwizzleComponent,
    FunctionRef,
} from "./ir_expr.cp";
import { Module, Function, Block, Statement, ShaderStage } from "./ir_stmt.cp";
import { Token, TokenValue, GlslTypeToken } from "./front_glsl_lexer.cp";
import { GlslError, GlslErrorKind, ExpectedToken } from "./front_glsl_error.cp";
import {
    StorageQualifier,
    ParameterQualifier,
    ParameterInfo,
    GlobalLookup,
    GlobalLookupKind,
    FunctionKind,
    Overload,
    FunctionDeclaration,
    EntryArg,
    VariableReference,
    FunctionCall,
    FunctionCallKind,
    HirExpr,
    HirExprKind,
    ProgramMeta,
} from "./front_glsl_ast.cp";
import {
    StmtContext,
    ExprPos,
    LoweredExpr,
    GlslContext,
    isPointerType,
    derefTypeInner,
    canImplicitlyConvert,
    implicitConversionRank,
    parseSwizzle,
    internGlslTypeToken,
    glslIntToLiteral,
    glslFloatToLiteral,
    scalarComponentCount,
} from "./front_glsl_context.cp";
import {
    lookupBuiltinVariable,
    isGlslBuiltinFunction,
    lowerBuiltinCall,
    BuiltinCallResult,
} from "./front_glsl_builtins.cp";

/// Cursor over a slice of lexed GLSL `Token`s.
pub struct TokenStream {
    tokens: []const Token,
    index: usize = 0,

    static fn init(tokens: []const Token): TokenStream {
        return TokenStream{
            tokens: tokens,
            index: 0,
        };
    }

    fn isEof(): bool {
        if (_.index >= _.tokens.len) {
            return true;
        }
        return _.tokens[_.index].value == .Eof;
    }

    fn peek(): Token {
        if (_.index < _.tokens.len) {
            return _.tokens[_.index];
        }
        return Token.eof(0);
    }

    fn peekAt(offset: usize): Token {
        const idx = _.index + offset;
        if (idx < _.tokens.len) {
            return _.tokens[idx];
        }
        return Token.eof(0);
    }

    fn currentSpan(): Span {
        return _.peek().meta;
    }

    fn bump(*_): Token {
        const tok = _.peek();
        if (_.index < _.tokens.len && tok.value != .Eof) {
            _.index += 1;
        }
        return tok;
    }

    fn bumpIf(*_, expected: TokenValue): Token? {
        const tok = _.peek();
        if (tok.value.sameTag(expected)) {
            _.index += 1;
            return tok;
        }
        return null;
    }

    fn expect(
        *_,
        allocator: std.mem.Allocator,
        expected: TokenValue,
        errors: *std.ArrayListUnmanaged(GlslError),
    ): Token? {
        const tok = _.peek();
        if (tok.value.sameTag(expected)) {
            _.index += 1;
            return tok;
        }
        let exp_arr = unsafe { allocator.alloc(ExpectedToken, 1) } catch return null;
        exp_arr[0] = .Token(expected);
        errors.append(allocator, GlslError.new(
            .InvalidToken { found: tok.value, expected: exp_arr },
            tok.meta,
        )) catch {};
        return null;
    }

    fn expectIdent(
        *_,
        allocator: std.mem.Allocator,
        errors: *std.ArrayListUnmanaged(GlslError),
    ): Token? {
        const tok = _.peek();
        switch (tok.value) {
            .Identifier => {
                _.index += 1;
                return tok;
            },
            else => {
                let exp_arr = unsafe { allocator.alloc(ExpectedToken, 1) } catch return null;
                exp_arr[0] = .Identifier;
                errors.append(allocator, GlslError.new(
                    .InvalidToken { found: tok.value, expected: exp_arr },
                    tok.meta,
                )) catch {};
                return null;
            },
        }
    }
}

/// Named type entry in `GlslProgramState`.
pub struct NamedTypeEntry {
    name: string,
    handle: Handle(Type),
}

/// Named global symbol entry in `GlslProgramState`.
pub struct NamedGlobalEntry {
    name: string,
    lookup: GlobalLookup,
}

/// Module-level GLSL symbol tables and IR builder state shared across expression,
/// statement, and top-level declaration parsers.
pub struct GlslProgramState {
    module: Module = Module.init(),
    meta: ProgramMeta,
    errors: std.ArrayListUnmanaged(GlslError) = std.ArrayListUnmanaged(GlslError).empty,
    lookup_type: std.ArrayListUnmanaged(NamedTypeEntry) = std.ArrayListUnmanaged(NamedTypeEntry).empty,
    lookup_global: std.ArrayListUnmanaged(NamedGlobalEntry) = std.ArrayListUnmanaged(NamedGlobalEntry).empty,
    lookup_function: std.ArrayListUnmanaged(FunctionDeclaration) = std.ArrayListUnmanaged(FunctionDeclaration).empty,
    entry_args: std.ArrayListUnmanaged(EntryArg) = std.ArrayListUnmanaged(EntryArg).empty,
    main_function: Handle(Function)? = null,

    static fn init(stage: ShaderStage): GlslProgramState {
        return GlslProgramState{
            module: Module.init(),
            meta: ProgramMeta.init(stage),
            errors: std.ArrayListUnmanaged(GlslError).empty,
            lookup_type: std.ArrayListUnmanaged(NamedTypeEntry).empty,
            lookup_global: std.ArrayListUnmanaged(NamedGlobalEntry).empty,
            lookup_function: std.ArrayListUnmanaged(FunctionDeclaration).empty,
            entry_args: std.ArrayListUnmanaged(EntryArg).empty,
            main_function: null,
        };
    }

    fn deinit(*_, allocator: std.mem.Allocator) {
        _.module.deinit(allocator);
        _.meta.deinit(allocator);
        _.errors.deinit(allocator);
        _.lookup_type.deinit(allocator);
        _.lookup_global.deinit(allocator);
        for (*fd of _.lookup_function.items) {
            fd.deinit(allocator);
        }
        _.lookup_function.deinit(allocator);
        _.entry_args.deinit(allocator);
    }

    /// Deinitializes auxiliary symbol tables while transferring ownership of `_.module` to the caller.
    fn deinitAuxOnly(*_, allocator: std.mem.Allocator) {
        _.meta.deinit(allocator);
        _.errors.deinit(allocator);
        _.lookup_type.deinit(allocator);
        _.lookup_global.deinit(allocator);
        for (*fd of _.lookup_function.items) {
            fd.deinit(allocator);
        }
        _.lookup_function.deinit(allocator);
        _.entry_args.deinit(allocator);
    }

    fn registerType(*_, allocator: std.mem.Allocator, name: string, handle: Handle(Type)): void! {
        for (*e of _.lookup_type.items) {
            if (std.mem.eql(u8, e.name, name)) {
                e.handle = handle;
                return;
            }
        }
        try _.lookup_type.append(allocator, NamedTypeEntry{ name: name, handle: handle });
    }

    fn findType(name: string): Handle(Type)? {
        for (e of _.lookup_type.items) {
            if (std.mem.eql(u8, e.name, name)) {
                return e.handle;
            }
        }
        return null;
    }

    fn registerGlobal(*_, allocator: std.mem.Allocator, name: string, lookup: GlobalLookup): void! {
        for (*e of _.lookup_global.items) {
            if (std.mem.eql(u8, e.name, name)) {
                e.lookup = lookup;
                return;
            }
        }
        try _.lookup_global.append(allocator, NamedGlobalEntry{ name: name, lookup: lookup });
    }

    fn findGlobal(name: string): GlobalLookup? {
        for (e of _.lookup_global.items) {
            if (std.mem.eql(u8, e.name, name)) {
                return e.lookup;
            }
        }
        return null;
    }

    fn getOrCreateFunctionDecl(
        *_,
        allocator: std.mem.Allocator,
        name: string,
    ): (*FunctionDeclaration)! {
        for (*fd of _.lookup_function.items) {
            if (std.mem.eql(u8, fd.name, name)) {
                return fd;
            }
        }
        try _.lookup_function.append(allocator, FunctionDeclaration.init(name));
        return &_.lookup_function.items[_.lookup_function.items.len - 1];
    }

    fn findFunctionDecl(name: string): (*const FunctionDeclaration)? {
        const items = _.lookup_function.items;
        let i: usize = 0;
        while (i < items.len) {
            if (std.mem.eql(u8, items[i].name, name)) {
                return &items[i];
            }
            i += 1;
        }
        return null;
    }

    /// Looks up a variable by name in local scope, global scope, or synthesizes a `gl_*` builtin.
    fn resolveVariable(
        *_,
        allocator: std.mem.Allocator,
        ctx: *GlslContext,
        name: string,
        span: Span,
        body: *Block,
    ): VariableReference?! {
        // 1. Local lexical scope
        if (local_ref := ctx.lookupLocalVar(name)) {
            return local_ref;
        }

        // 2. Module global scope
        if (glob := _.findGlobal(name)) {
            return try _.materializeGlobalLookup(allocator, ctx, glob, span, body);
        }

        // 3. Built-in `gl_*` variable synthesis
        if (desc := lookupBuiltinVariable(name, _.meta.stage)) {
            const ty_handle = try _.module.types.insert(allocator, Type.unnamed(desc.ty), span);
            const gv = try _.module.global_variables.append(allocator, GlobalVariable{
                name: desc.name,
                space: .Private,
                binding: null,
                ty: ty_handle,
                init: null,
            }, span);
            const entry_idx = _.entry_args.items.len;
            try _.entry_args.append(allocator, EntryArg{
                name: desc.name,
                binding: .BuiltIn(desc.builtin),
                handle: gv,
                storage: desc.storage,
            });
            const glob = GlobalLookup{
                kind: .Variable(gv),
                entry_arg: entry_idx,
                mutable: desc.mutable,
            };
            try _.registerGlobal(allocator, desc.name, glob);
            return try _.materializeGlobalLookup(allocator, ctx, glob, span, body);
        }

        return null;
    }

    fn materializeGlobalLookup(
        *_,
        allocator: std.mem.Allocator,
        ctx: *GlslContext,
        glob: GlobalLookup,
        span: Span,
        body: *Block,
    ): VariableReference! {
        return switch (glob.kind) {
            .Variable(gv) => blk: {
                const expr = try ctx.addExpression(allocator, .GlobalVariable(gv), span, body);
                const gv_space = _.module.global_variables.get(gv).space;
                const needs_load = gv_space != .Handle;
                break :blk VariableReference{
                    expr: expr,
                    load: needs_load,
                    mutable: glob.mutable,
                    constant: null,
                    constant_ty: null,
                    entry_arg: glob.entry_arg,
                };
            },
            .Constant { constant, ty } => blk: {
                const expr = try ctx.addExpression(allocator, .Constant(constant), span, body);
                break :blk VariableReference{
                    expr: expr,
                    load: false,
                    mutable: false,
                    constant: constant,
                    constant_ty: ty,
                    entry_arg: null,
                };
            },
            .Override { override_handle, ty } => blk: {
                const expr = try ctx.addExpression(allocator, .Override(override_handle), span, body);
                break :blk VariableReference{
                    expr: expr,
                    load: false,
                    mutable: false,
                    constant: null,
                    constant_ty: ty,
                    entry_arg: null,
                };
            },
            .BlockSelect { variable, member_index } => blk: {
                const base = try ctx.addExpression(allocator, .GlobalVariable(variable), span, body);
                const member_ptr = try ctx.addExpression(allocator, .AccessIndex {
                    base: base,
                    index: member_index,
                }, span, body);
                break :blk VariableReference{
                    expr: member_ptr,
                    load: true,
                    mutable: glob.mutable,
                    constant: null,
                    constant_ty: null,
                    entry_arg: glob.entry_arg,
                };
            },
        };
    }
}

// ============================================================================
// GLSL Expression Parser (Recursive Descent / Precedence Climbing)
// ============================================================================

/// Parses a full comma-separated GLSL expression.
pub fn parseExpression(
    allocator: std.mem.Allocator,
    stream: *TokenStream,
    state: *GlslProgramState,
    ctx: *GlslContext,
    stmt: *StmtContext,
    body: *Block,
): Handle(HirExpr)?! {
    const first = try parseAssignment(allocator, stream, state, ctx, stmt, body) ?? return null;
    if (stream.peek().value != .Comma) {
        return first;
    }
    let seq = std.ArrayListUnmanaged(Handle(HirExpr)).empty;
    errdefer seq.deinit(allocator);
    try seq.append(allocator, first);
    let total_span = stmt.get(first).meta;
    while (stream.bumpIf(.Comma) != null) {
        if (next := try parseAssignment(allocator, stream, state, ctx, stmt, body)) {
            total_span.subsume(stmt.get(next).meta);
            try seq.append(allocator, next);
        } else {
            break;
        }
    }
    return try stmt.append(allocator, HirExpr{
        kind: .Sequence(seq),
        meta: total_span,
    });
}

/// Parses an assignment expression (`lhs = rhs`, `lhs += rhs`, etc.) or falls through to conditional.
pub fn parseAssignment(
    allocator: std.mem.Allocator,
    stream: *TokenStream,
    state: *GlslProgramState,
    ctx: *GlslContext,
    stmt: *StmtContext,
    body: *Block,
): Handle(HirExpr)?! {
    const lhs = try parseConditional(allocator, stream, state, ctx, stmt, body) ?? return null;
    const tok = stream.peek();
    if (!tok.value.isAssignmentOp()) {
        return lhs;
    }
    * = stream.bump();
    const rhs_opt = try parseAssignment(allocator, stream, state, ctx, stmt, body);
    if (rhs_opt == null) {
        try state.errors.append(allocator, GlslError.semantic("Expected expression after assignment operator", tok.meta));
        return lhs;
    }
    const rhs = rhs_opt.?;
    const span = stmt.get(lhs).meta.merged(stmt.get(rhs).meta);
    if (tok.value == .Assign) {
        return try stmt.append(allocator, HirExpr{
            kind: .Assign { tgt: lhs, value: rhs },
            meta: span,
        });
    }
    // Compound assignment (`a += b` -> `a = a + b`)
    const bin_op: BinaryOperator = switch (tok.value) {
        .AddAssign => .Add,
        .SubAssign => .Subtract,
        .MulAssign => .Multiply,
        .DivAssign => .Divide,
        .ModAssign => .Modulo,
        .LeftAssign => .ShiftLeft,
        .RightAssign => .ShiftRight,
        .AndAssign => .And,
        .XorAssign => .ExclusiveOr,
        .OrAssign => .InclusiveOr,
        else => .Add,
    };
    const combined = try stmt.append(allocator, HirExpr{
        kind: .Binary { left: lhs, op: bin_op, right: rhs },
        meta: span,
    });
    return try stmt.append(allocator, HirExpr{
        kind: .Assign { tgt: lhs, value: combined },
        meta: span,
    });
}

/// Parses a ternary conditional expression `cond ? accept : reject`.
pub fn parseConditional(
    allocator: std.mem.Allocator,
    stream: *TokenStream,
    state: *GlslProgramState,
    ctx: *GlslContext,
    stmt: *StmtContext,
    body: *Block,
): Handle(HirExpr)?! {
    const cond = try parseBinary(allocator, stream, state, ctx, stmt, body, 0) ?? return null;
    if (stream.bumpIf(.Question) == null) {
        return cond;
    }
    const accept_opt = try parseExpression(allocator, stream, state, ctx, stmt, body);
    if (accept_opt == null) {
        try state.errors.append(allocator, GlslError.semantic("Expected expression after '?'", stream.currentSpan()));
        return cond;
    }
    const accept = accept_opt.?;
    * = stream.expect(allocator, .Colon, &state.errors);
    const reject_opt = try parseAssignment(allocator, stream, state, ctx, stmt, body);
    if (reject_opt == null) {
        try state.errors.append(allocator, GlslError.semantic("Expected expression after ':'", stream.currentSpan()));
        return cond;
    }
    const reject = reject_opt.?;
    const span = stmt.get(cond).meta.merged(stmt.get(reject).meta);
    return try stmt.append(allocator, HirExpr{
        kind: .Conditional {
            condition: cond,
            accept: accept,
            reject: reject,
        },
        meta: span,
    });
}

/// Operator precedence table for GLSL binary operators (0 = lowest `||`, 10 = highest `* / %`).
struct BinOpInfo {
    op: BinaryOperator,
    prec: u8,
}

fn tokenToBinOp(tv: TokenValue): BinOpInfo? {
    return switch (tv) {
        .OrOp => BinOpInfo{ op: .LogicalOr, prec: 0 },
        .XorOp => BinOpInfo{ op: .NotEqual, prec: 1 }, // GLSL `^^` on bools is equivalent to `!=`
        .AndOp => BinOpInfo{ op: .LogicalAnd, prec: 2 },
        .VerticalBar => BinOpInfo{ op: .InclusiveOr, prec: 3 },
        .Caret => BinOpInfo{ op: .ExclusiveOr, prec: 4 },
        .Ampersand => BinOpInfo{ op: .And, prec: 5 },
        .EqualOp => BinOpInfo{ op: .Equal, prec: 6 },
        .NotEqualOp => BinOpInfo{ op: .NotEqual, prec: 6 },
        .LeftAngle => BinOpInfo{ op: .Less, prec: 7 },
        .RightAngle => BinOpInfo{ op: .Greater, prec: 7 },
        .LessEqualOp => BinOpInfo{ op: .LessEqual, prec: 7 },
        .GreaterEqualOp => BinOpInfo{ op: .GreaterEqual, prec: 7 },
        .LeftOp => BinOpInfo{ op: .ShiftLeft, prec: 8 },
        .RightOp => BinOpInfo{ op: .ShiftRight, prec: 8 },
        .Plus => BinOpInfo{ op: .Add, prec: 9 },
        .Dash => BinOpInfo{ op: .Subtract, prec: 9 },
        .Star => BinOpInfo{ op: .Multiply, prec: 10 },
        .Slash => BinOpInfo{ op: .Divide, prec: 10 },
        .Percent => BinOpInfo{ op: .Modulo, prec: 10 },
        else => null,
    };
}

fn parseBinary(
    allocator: std.mem.Allocator,
    stream: *TokenStream,
    state: *GlslProgramState,
    ctx: *GlslContext,
    stmt: *StmtContext,
    body: *Block,
    min_prec: u8,
): Handle(HirExpr)?! {
    let lhs = try parseUnary(allocator, stream, state, ctx, stmt, body) ?? return null;
    while (true) {
        const info = tokenToBinOp(stream.peek().value) ?? break;
        if (info.prec < min_prec) {
            break;
        }
        * = stream.bump();
        const rhs_opt = try parseBinary(allocator, stream, state, ctx, stmt, body, info.prec + 1);
        if (rhs_opt == null) {
            try state.errors.append(allocator, GlslError.semantic("Expected right-hand operand", stream.currentSpan()));
            return lhs;
        }
        const rhs = rhs_opt.?;
        const span = stmt.get(lhs).meta.merged(stmt.get(rhs).meta);
        lhs = try stmt.append(allocator, HirExpr{
            kind: .Binary { left: lhs, op: info.op, right: rhs },
            meta: span,
        });
    }
    return lhs;
}

fn parseUnary(
    allocator: std.mem.Allocator,
    stream: *TokenStream,
    state: *GlslProgramState,
    ctx: *GlslContext,
    stmt: *StmtContext,
    body: *Block,
): Handle(HirExpr)?! {
    const tok = stream.peek();
    switch (tok.value) {
        .Plus => {
            * = stream.bump();
            return try parseUnary(allocator, stream, state, ctx, stmt, body);
        },
        .Dash => {
            * = stream.bump();
            const sub = try parseUnary(allocator, stream, state, ctx, stmt, body) ?? return null;
            return try stmt.append(allocator, HirExpr{
                kind: .Unary { op: .Negate, expr: sub },
                meta: tok.meta.merged(stmt.get(sub).meta),
            });
        },
        .Bang => {
            * = stream.bump();
            const sub = try parseUnary(allocator, stream, state, ctx, stmt, body) ?? return null;
            return try stmt.append(allocator, HirExpr{
                kind: .Unary { op: .LogicalNot, expr: sub },
                meta: tok.meta.merged(stmt.get(sub).meta),
            });
        },
        .Tilde => {
            * = stream.bump();
            const sub = try parseUnary(allocator, stream, state, ctx, stmt, body) ?? return null;
            return try stmt.append(allocator, HirExpr{
                kind: .Unary { op: .BitwiseNot, expr: sub },
                meta: tok.meta.merged(stmt.get(sub).meta),
            });
        },
        .Increment => {
            * = stream.bump();
            const sub = try parseUnary(allocator, stream, state, ctx, stmt, body) ?? return null;
            return try stmt.append(allocator, HirExpr{
                kind: .PrePostfix { op: .Add, postfix: false, expr: sub },
                meta: tok.meta.merged(stmt.get(sub).meta),
            });
        },
        .Decrement => {
            * = stream.bump();
            const sub = try parseUnary(allocator, stream, state, ctx, stmt, body) ?? return null;
            return try stmt.append(allocator, HirExpr{
                kind: .PrePostfix { op: .Subtract, postfix: false, expr: sub },
                meta: tok.meta.merged(stmt.get(sub).meta),
            });
        },
        else => return try parsePostfix(allocator, stream, state, ctx, stmt, body),
    }
}

fn parsePostfix(
    allocator: std.mem.Allocator,
    stream: *TokenStream,
    state: *GlslProgramState,
    ctx: *GlslContext,
    stmt: *StmtContext,
    body: *Block,
): Handle(HirExpr)?! {
    let base = try parsePrimary(allocator, stream, state, ctx, stmt, body) ?? return null;
    while (true) {
        const tok = stream.peek();
        switch (tok.value) {
            .LeftBracket => {
                * = stream.bump();
                const idx_opt = try parseExpression(allocator, stream, state, ctx, stmt, body);
                if (idx_opt == null) {
                    try state.errors.append(allocator, GlslError.semantic("Expected index expression inside '[]'", tok.meta));
                    return base;
                }
                const idx = idx_opt.?;
                const rb = stream.expect(allocator, .RightBracket, &state.errors);
                const end_span = if (r := rb) r.meta else stmt.get(idx).meta;
                base = try stmt.append(allocator, HirExpr{
                    kind: .Access { base: base, index: idx },
                    meta: stmt.get(base).meta.merged(end_span),
                });
            },
            .Dot => {
                * = stream.bump();
                const field_tok = stream.expectIdent(allocator, &state.errors) ?? return base;
                const field_name = switch (field_tok.value) {
                    .Identifier(s) => s,
                    else => "",
                };
                // Check for method call `expr.length()`
                if (stream.bumpIf(.LeftParen) != null) {
                    let args = std.ArrayListUnmanaged(Handle(HirExpr)).empty;
                    errdefer args.deinit(allocator);
                    if (stream.peek().value != .RightParen) {
                        while (true) {
                            if (arg := try parseAssignment(allocator, stream, state, ctx, stmt, body)) {
                                try args.append(allocator, arg);
                            } else {
                                break;
                            }
                            if (stream.bumpIf(.Comma) == null) {
                                break;
                            }
                        }
                    }
                    const rp = stream.expect(allocator, .RightParen, &state.errors);
                    const end_span = if (r := rp) r.meta else field_tok.meta;
                    base = try stmt.append(allocator, HirExpr{
                        kind: .Method { expr: base, name: field_name, args: args },
                        meta: stmt.get(base).meta.merged(end_span),
                    });
                } else {
                    base = try stmt.append(allocator, HirExpr{
                        kind: .Select { base: base, field: field_name },
                        meta: stmt.get(base).meta.merged(field_tok.meta),
                    });
                }
            },
            .Increment => {
                * = stream.bump();
                base = try stmt.append(allocator, HirExpr{
                    kind: .PrePostfix { op: .Add, postfix: true, expr: base },
                    meta: stmt.get(base).meta.merged(tok.meta),
                });
            },
            .Decrement => {
                * = stream.bump();
                base = try stmt.append(allocator, HirExpr{
                    kind: .PrePostfix { op: .Subtract, postfix: true, expr: base },
                    meta: stmt.get(base).meta.merged(tok.meta),
                });
            },
            else => break,
        }
    }
    return base;
}

fn parsePrimary(
    allocator: std.mem.Allocator,
    stream: *TokenStream,
    state: *GlslProgramState,
    ctx: *GlslContext,
    stmt: *StmtContext,
    body: *Block,
): Handle(HirExpr)?! {
    const tok = stream.peek();
    switch (tok.value) {
        .IntConstant(iv) => {
            * = stream.bump();
            return try stmt.append(allocator, HirExpr{
                kind: .Literal(glslIntToLiteral(iv)),
                meta: tok.meta,
            });
        },
        .FloatConstant(fv) => {
            * = stream.bump();
            return try stmt.append(allocator, HirExpr{
                kind: .Literal(glslFloatToLiteral(fv)),
                meta: tok.meta,
            });
        },
        .BoolConstant(bv) => {
            * = stream.bump();
            return try stmt.append(allocator, HirExpr{
                kind: .Literal(.Bool(bv)),
                meta: tok.meta,
            });
        },
        .LeftParen => {
            * = stream.bump();
            const inner = try parseExpression(allocator, stream, state, ctx, stmt, body);
            * = stream.expect(allocator, .RightParen, &state.errors);
            return inner;
        },
        .TypeName(ty_tok) => {
            * = stream.bump();
            const base_ty_opt = try internGlslTypeToken(allocator, &state.module.types, ty_tok, tok.meta);
            if (base_ty_opt == null) {
                try state.errors.append(allocator, GlslError.semantic("Cannot construct void type", tok.meta));
                return null;
            }
            const base_ty = base_ty_opt.?;
            // Optional array constructor suffix `float[3](...)` or `float[](...)`
            const ctor_ty = try parseOptionalConstructorArrayType(allocator, stream, state, ctx, stmt, body, base_ty, tok.meta);
            return try parseCallArgs(allocator, stream, state, ctx, stmt, body, .TypeConstructor(ctor_ty), tok.meta);
        },
        .Identifier(name) => {
            * = stream.bump();
            // Function call or user-defined struct/array type constructor
            if (stream.peek().value == .LeftParen || stream.peek().value == .LeftBracket) {
                if (struct_ty := state.findType(name)) {
                    if (stream.peek().value == .LeftParen ||
                        (stream.peek().value == .LeftBracket && isArrayConstructorAhead(stream)))
                    {
                        const ctor_ty = try parseOptionalConstructorArrayType(allocator, stream, state, ctx, stmt, body, struct_ty, tok.meta);
                        return try parseCallArgs(allocator, stream, state, ctx, stmt, body, .TypeConstructor(ctor_ty), tok.meta);
                    }
                }
                if (stream.peek().value == .LeftParen) {
                    return try parseCallArgs(allocator, stream, state, ctx, stmt, body, .Function(name), tok.meta);
                }
            }
            // Variable reference
            if (var_ref := try state.resolveVariable(allocator, ctx, name, tok.meta, body)) {
                return try stmt.append(allocator, HirExpr{
                    kind: .Variable(var_ref),
                    meta: tok.meta,
                });
            }
            try state.errors.append(allocator, GlslError.new(.UnknownVariable(name), tok.meta));
            // Recover with a zero literal so parsing can continue
            return try stmt.append(allocator, HirExpr{
                kind: .Literal(.F32(0.0)),
                meta: tok.meta,
            });
        },
        else => return null,
    }
}

fn isArrayConstructorAhead(stream: *const TokenStream): bool {
    let i: usize = 0;
    let depth: i32 = 0;
    while (stream.index + i < stream.tokens.len) {
        const tv = stream.tokens[stream.index + i].value;
        if (tv == .LeftBracket) {
            depth += 1;
        } else if (tv == .RightBracket) {
            depth -= 1;
            if (depth == 0) {
                const next_idx = stream.index + i + 1;
                if (next_idx < stream.tokens.len) {
                    const ntv = stream.tokens[next_idx].value;
                    return ntv == .LeftParen || ntv == .LeftBracket;
                }
                return false;
            }
        } else if (tv == .Eof || tv == .Semicolon) {
            return false;
        }
        i += 1;
    }
    return false;
}

fn parseOptionalConstructorArrayType(
    allocator: std.mem.Allocator,
    stream: *TokenStream,
    state: *GlslProgramState,
    ctx: *GlslContext,
    stmt: *StmtContext,
    body: *Block,
    base_ty: Handle(Type),
    span: Span,
): Handle(Type)! {
    let ty = base_ty;
    while (stream.bumpIf(.LeftBracket) != null) {
        let arr_size: ArraySize = .Dynamic;
        if (stream.peek().value != .RightBracket) {
            if (len_hir := try parseAssignment(allocator, stream, state, ctx, stmt, body)) {
                if (len_u32 := evalHirConstU32(stmt, len_hir)) {
                    arr_size = .Constant(len_u32);
                }
            }
        }
        * = stream.expect(allocator, .RightBracket, &state.errors);
        const elem_stride = state.module.types.get(ty).inner.size();
        ty = try state.module.types.insert(allocator, Type.unnamed(.Array {
            base: ty,
            size: arr_size,
            stride: elem_stride,
        }), span);
    }
    return ty;
}

fn parseCallArgs(
    allocator: std.mem.Allocator,
    stream: *TokenStream,
    state: *GlslProgramState,
    ctx: *GlslContext,
    stmt: *StmtContext,
    body: *Block,
    kind: FunctionCallKind,
    start_span: Span,
): Handle(HirExpr)?! {
    * = stream.expect(allocator, .LeftParen, &state.errors);
    let args = std.ArrayListUnmanaged(Handle(HirExpr)).empty;
    errdefer args.deinit(allocator);
    if (stream.peek().value != .RightParen) {
        while (true) {
            if (arg := try parseAssignment(allocator, stream, state, ctx, stmt, body)) {
                try args.append(allocator, arg);
            } else {
                break;
            }
            if (stream.bumpIf(.Comma) == null) {
                break;
            }
        }
    }
    const rp = stream.expect(allocator, .RightParen, &state.errors);
    const end_span = if (r := rp) r.meta else start_span;
    return try stmt.append(allocator, HirExpr{
        kind: .Call(FunctionCall{
            kind: kind,
            args: args,
        }),
        meta: start_span.merged(end_span),
    });
}

/// Evaluates a simple constant integer HIR expression (used for array lengths, switch cases, layout values).
pub fn evalHirConstI64(stmt: *const StmtContext, handle: Handle(HirExpr)): i64? {
    const expr = stmt.get(handle);
    return switch (expr.kind) {
        .Literal(lit) => switch (lit) {
            .I32(v) => i64(v),
            .U32(v) => i64(v),
            .I64(v) => v,
            .U64(v) => @bitCast(v),
            .AbstractInt(v) => v,
            else => null,
        },
        .Unary { op, expr: sub } => blk: {
            const v = evalHirConstI64(stmt, sub) ?? break :blk null;
            break :blk switch (op) {
                .Negate => 0 -% v,
                .BitwiseNot => ~v,
                .LogicalNot => if (v == 0) 1 else 0,
            };
        },
        .Binary { left, op, right } => blk: {
            const l = evalHirConstI64(stmt, left) ?? break :blk null;
            const r = evalHirConstI64(stmt, right) ?? break :blk null;
            break :blk switch (op) {
                .Add => l +% r,
                .Subtract => l -% r,
                .Multiply => l *% r,
                .Divide => if (r != 0) @divTrunc(l, r) else null,
                .Modulo => if (r != 0) @rem(l, r) else null,
                .And => l & r,
                .InclusiveOr => l | r,
                .ExclusiveOr => l ^ r,
                .ShiftLeft => l << u6(u64(@bitCast(r)) & 63),
                .ShiftRight => l >> u6(u64(@bitCast(r)) & 63),
                else => null,
            };
        },
        else => null,
    };
}

pub fn evalHirConstU32(stmt: *const StmtContext, handle: Handle(HirExpr)): u32? {
    if (v := evalHirConstI64(stmt, handle)) {
        if (v >= 0 && v <= std.math.maxInt(u32)) {
            return u32(v);
        }
    }
    return null;
}

// ============================================================================
// HIR-to-Naga-IR Expression Lowering
// ============================================================================

/// Lowers an `HirExpr` into Naga IR expressions/statements, returning `LoweredExpr`.
pub fn lowerHirExpr(
    allocator: std.mem.Allocator,
    state: *GlslProgramState,
    ctx: *GlslContext,
    stmt: *const StmtContext,
    handle: Handle(HirExpr),
    pos: ExprPos,
    body: *Block,
): LoweredExpr! {
    const hir = stmt.get(handle);
    const span = hir.meta;

    let out: LoweredExpr = undefined;
    switch (hir.kind) {
        .Literal(lit) => {
            const h = try ctx.addLiteral(allocator, lit, span, body);
            out = LoweredExpr{ handle: h, is_pointer: false, mutable: false };
        },

        .Variable(var_ref) => {
            if (pos == .Rhs && var_ref.load) {
                const loaded = try ctx.addExpression(allocator, .Load { pointer: var_ref.expr }, span, body);
                out = LoweredExpr{ handle: loaded, is_pointer: false, mutable: var_ref.mutable };
            } else {
                out = LoweredExpr{
                    handle: var_ref.expr,
                    is_pointer: var_ref.load,
                    mutable: var_ref.mutable,
                };
            }
        },

        .Sequence(seq) => {
            let last = LoweredExpr{
                handle: try ctx.addLiteral(allocator, .I32(0), span, body),
                is_pointer: false,
                mutable: false,
            };
            let i: usize = 0;
            while (i < seq.items.len) {
                const sub_pos: ExprPos = if (i + 1 == seq.items.len) pos else .Rhs;
                last = try lowerHirExpr(allocator, state, ctx, stmt, seq.items[i], sub_pos, body);
                i += 1;
            }
            out = last;
        },

        .Unary { op, expr: sub_hir } => {
            const sub = try lowerHirExpr(allocator, state, ctx, stmt, sub_hir, .Rhs, body);
            const val = try ctx.loadIfPointer(allocator, sub.handle, span, body);
            const h = try ctx.addExpression(allocator, .Unary { op: op, expr: val }, span, body);
            out = LoweredExpr{ handle: h, is_pointer: false, mutable: false };
        },

        .Binary { left: l_hir, op, right: r_hir } => {
            const l = try lowerHirExpr(allocator, state, ctx, stmt, l_hir, .Rhs, body);
            const r = try lowerHirExpr(allocator, state, ctx, stmt, r_hir, .Rhs, body);
            const lv = try ctx.loadIfPointer(allocator, l.handle, span, body);
            const rv = try ctx.loadIfPointer(allocator, r.handle, span, body);
            const harm = try ctx.harmonizeBinaryOperands(allocator, op, lv, span, rv, span, body);
            const h = try ctx.addExpression(allocator, .Binary {
                op: op,
                left: harm.left,
                right: harm.right,
            }, span, body);
            out = LoweredExpr{ handle: h, is_pointer: false, mutable: false };
        },

        .Conditional { condition, accept, reject } => {
            const c = try lowerHirExpr(allocator, state, ctx, stmt, condition, .Rhs, body);
            const cv = try ctx.loadIfPointer(allocator, c.handle, span, body);
            const a = try lowerHirExpr(allocator, state, ctx, stmt, accept, .Rhs, body);
            const r = try lowerHirExpr(allocator, state, ctx, stmt, reject, .Rhs, body);
            const av = try ctx.loadIfPointer(allocator, a.handle, span, body);
            const rv = try ctx.loadIfPointer(allocator, r.handle, span, body);
            const h = try ctx.addExpression(allocator, .Select {
                condition: cv,
                accept: av,
                reject: rv,
            }, span, body);
            out = LoweredExpr{ handle: h, is_pointer: false, mutable: false };
        },

        .Access { base: base_hir, index: idx_hir } => {
            const const_idx = evalHirConstU32(stmt, idx_hir);
            const base_pos: ExprPos = switch (pos) {
                .Lhs => .Lhs,
                else => .AccessBase { constant_index: const_idx != null },
            };
            const base_low = try lowerHirExpr(allocator, state, ctx, stmt, base_hir, base_pos, body);
            let res_expr: Handle(Expression) = undefined;
            if (ci := const_idx) {
                res_expr = try ctx.addExpression(allocator, .AccessIndex {
                    base: base_low.handle,
                    index: ci,
                }, span, body);
            } else {
                const idx_low = try lowerHirExpr(allocator, state, ctx, stmt, idx_hir, .Rhs, body);
                const idx_val = try ctx.loadIfPointer(allocator, idx_low.handle, span, body);
                res_expr = try ctx.addExpression(allocator, .Access {
                    base: base_low.handle,
                    index: idx_val,
                }, span, body);
            }
            if (pos == .Rhs && base_low.is_pointer) {
                const loaded = try ctx.loadIfPointer(allocator, res_expr, span, body);
                out = LoweredExpr{ handle: loaded, is_pointer: false, mutable: base_low.mutable };
            } else {
                out = LoweredExpr{
                    handle: res_expr,
                    is_pointer: base_low.is_pointer,
                    mutable: base_low.mutable,
                };
            }
        },

        .Select { base: base_hir, field } => {
            const base_pos: ExprPos = if (pos == .Lhs) .Lhs else .AccessBase { constant_index: true };
            const base_low = try lowerHirExpr(allocator, state, ctx, stmt, base_hir, base_pos, body);
            const raw_inner = try ctx.resolveTypeInner(allocator, base_low.handle, span);
            const base_inner = derefTypeInner(raw_inner, &state.module.types);
            let sel_res: LoweredExpr = base_low;
            let sel_found = false;

            switch (base_inner) {
                .Struct { members } => {
                    let i: u32 = 0;
                    while (usize(i) < members.len) {
                        if (mname := members[usize(i)].name) {
                            if (std.mem.eql(u8, mname, field)) {
                                const acc = try ctx.addExpression(allocator, .AccessIndex {
                                    base: base_low.handle,
                                    index: i,
                                }, span, body);
                                if (pos == .Rhs && base_low.is_pointer) {
                                    const loaded = try ctx.loadIfPointer(allocator, acc, span, body);
                                    sel_res = LoweredExpr{ handle: loaded, is_pointer: false, mutable: base_low.mutable };
                                } else {
                                    sel_res = LoweredExpr{
                                        handle: acc,
                                        is_pointer: base_low.is_pointer,
                                        mutable: base_low.mutable,
                                    };
                                }
                                sel_found = true;
                                break;
                            }
                        }
                        i += 1;
                    }
                    if (!sel_found) {
                        try state.errors.append(allocator, GlslError.new(.UnknownField(field), span));
                    }
                },
                .Vector { size } => {
                    if (swiz := parseSwizzle(field)) {
                        if (swiz.len == 1 && pos == .Lhs && base_low.is_pointer) {
                            const acc = try ctx.addExpression(allocator, .AccessIndex {
                                base: base_low.handle,
                                index: u32(swiz.components[0].index()),
                            }, span, body);
                            sel_res = LoweredExpr{ handle: acc, is_pointer: true, mutable: base_low.mutable };
                        } else {
                            const loaded_vec = try ctx.loadIfPointer(allocator, base_low.handle, span, body);
                            const swiz_expr = try ctx.lowerSwizzle(allocator, loaded_vec, size, swiz, span, body);
                            sel_res = LoweredExpr{ handle: swiz_expr, is_pointer: false, mutable: false };
                        }
                        sel_found = true;
                    }
                    if (!sel_found) {
                        try state.errors.append(allocator, GlslError.new(.UnknownField(field), span));
                    }
                },
                else => {
                    try state.errors.append(allocator, GlslError.new(.UnknownField(field), span));
                },
            }
            out = sel_res;
        },

        .Assign { tgt, value } => {
            out = try lowerAssignment(allocator, state, ctx, stmt, tgt, value, span, body);
        },

        .PrePostfix { op, postfix, expr: sub_hir } => {
            const lhs = try lowerHirExpr(allocator, state, ctx, stmt, sub_hir, .Lhs, body);
            const old_val = try ctx.loadIfPointer(allocator, lhs.handle, span, body);
            const ty_inner = try ctx.resolveTypeInner(allocator, old_val, span);
            const one_lit = if (s := ty_inner.scalar()) (Literal.one(s) ?? .I32(1)) else .I32(1);
            let one_expr = try ctx.addLiteral(allocator, one_lit, span, body);
            switch (ty_inner) {
                .Vector { size } => {
                    one_expr = try ctx.splat(allocator, one_expr, size, span, body);
                },
                else => {},
            }
            const new_val = try ctx.addExpression(allocator, .Binary {
                op: op,
                left: old_val,
                right: one_expr,
            }, span, body);
            try ctx.emitRestart(allocator, body, span);
            try body.push(allocator, .Store { pointer: lhs.handle, value: new_val }, span);
            out = LoweredExpr{
                handle: if (postfix) old_val else new_val,
                is_pointer: false,
                mutable: false,
            };
        },

        .Method { expr: recv_hir, name, args } => {
            * = args;
            let meth_res: LoweredExpr? = null;
            if (std.mem.eql(u8, name, "length")) {
                const recv = try lowerHirExpr(allocator, state, ctx, stmt, recv_hir, .AccessBase { constant_index: true }, body);
                const raw_inner = try ctx.resolveTypeInner(allocator, recv.handle, span);
                const recv_inner = derefTypeInner(raw_inner, &state.module.types);
                switch (recv_inner) {
                    .Vector { size } => {
                        const h = try ctx.addLiteral(allocator, .I32(i32(size.asU32())), span, body);
                        meth_res = LoweredExpr{ handle: h, is_pointer: false, mutable: false };
                    },
                    .Matrix { columns } => {
                        const h = try ctx.addLiteral(allocator, .I32(i32(columns.asU32())), span, body);
                        meth_res = LoweredExpr{ handle: h, is_pointer: false, mutable: false };
                    },
                    .Array { size } => switch (size) {
                        .Constant(n) => {
                            const h = try ctx.addLiteral(allocator, .I32(i32(n)), span, body);
                            meth_res = LoweredExpr{ handle: h, is_pointer: false, mutable: false };
                        },
                        .Dynamic | .Pending => {
                            const len_u32 = try ctx.addExpression(allocator, .ArrayLength(recv.handle), span, body);
                            const len_i32 = try ctx.explicitConversion(allocator, len_u32, span, Scalar.I32, body);
                            meth_res = LoweredExpr{ handle: len_i32, is_pointer: false, mutable: false };
                        },
                    },
                    else => {},
                }
            }
            if (mr := meth_res) {
                out = mr;
            } else {
                try state.errors.append(allocator, GlslError.semantic("Unknown method call", span));
                const fallback = try ctx.addLiteral(allocator, .I32(0), span, body);
                out = LoweredExpr{ handle: fallback, is_pointer: false, mutable: false };
            }
        },

        .Call(call) => {
            out = try lowerCall(allocator, state, ctx, stmt, call, span, body);
        },
    }
    return out;
}

/// Lowers an assignment `tgt = value`, supporting both direct pointer stores and
/// multi-component vector swizzle writes (e.g. `v.xz = vec2(1.0, 2.0)`).
fn lowerAssignment(
    allocator: std.mem.Allocator,
    state: *GlslProgramState,
    ctx: *GlslContext,
    stmt: *const StmtContext,
    tgt: Handle(HirExpr),
    value: Handle(HirExpr),
    span: Span,
    body: *Block,
): LoweredExpr! {
    const val_low = try lowerHirExpr(allocator, state, ctx, stmt, value, .Rhs, body);
    let rhs_val = try ctx.loadIfPointer(allocator, val_low.handle, span, body);

    // Special case: multi-component swizzle write `vec.xy = rhs`
    const tgt_hir = stmt.get(tgt);
    switch (tgt_hir.kind) {
        .Select { base: base_hir, field } => {
            if (swiz := parseSwizzle(field)) {
                if (swiz.len > 1) {
                    if (swiz.has_duplicates) {
                        try state.errors.append(allocator, GlslError.semantic("Duplicate swizzle component on LHS of assignment", span));
                    }
                    const base_low = try lowerHirExpr(allocator, state, ctx, stmt, base_hir, .Lhs, body);
                    try ctx.emitRestart(allocator, body, span);
                    let i: u8 = 0;
                    while (i < swiz.len) {
                        const dst_ptr = try ctx.addExpression(allocator, .AccessIndex {
                            base: base_low.handle,
                            index: u32(swiz.components[usize(i)].index()),
                        }, span, body);
                        const src_comp = try ctx.addExpression(allocator, .AccessIndex {
                            base: rhs_val,
                            index: u32(i),
                        }, span, body);
                        try ctx.emitRestart(allocator, body, span);
                        try body.push(allocator, .Store { pointer: dst_ptr, value: src_comp }, span);
                        i += 1;
                    }
                    return LoweredExpr{ handle: rhs_val, is_pointer: false, mutable: false };
                }
            }
        },
        else => {},
    }

    const lhs_low = try lowerHirExpr(allocator, state, ctx, stmt, tgt, .Lhs, body);
    const lhs_inner = derefTypeInner(try ctx.resolveTypeInner(allocator, lhs_low.handle, span), &state.module.types);
    if (dst_scalar := lhs_inner.scalar()) {
        rhs_val = try ctx.implicitConversion(allocator, rhs_val, span, dst_scalar, body);
    }
    try ctx.emitRestart(allocator, body, span);
    try body.push(allocator, .Store { pointer: lhs_low.handle, value: rhs_val }, span);
    return LoweredExpr{ handle: rhs_val, is_pointer: false, mutable: false };
}

/// Lowers a GLSL function call or type constructor call.
fn lowerCall(
    allocator: std.mem.Allocator,
    state: *GlslProgramState,
    ctx: *GlslContext,
    stmt: *const StmtContext,
    call: FunctionCall,
    span: Span,
    body: *Block,
): LoweredExpr! {
    switch (call.kind) {
        .TypeConstructor(ty_handle) => {
            const h = try lowerTypeConstructor(allocator, state, ctx, stmt, ty_handle, call.args.items, span, body);
            return LoweredExpr{ handle: h, is_pointer: false, mutable: false };
        },
        .Function(name) => {
            // 1. User-defined function overload lookup
            if (decl := state.findFunctionDecl(name)) {
                return try lowerUserFunctionCall(allocator, state, ctx, stmt, decl, call.args.items, span, body);
            }

            // 2. Builtin stdlib function
            if (isGlslBuiltinFunction(name)) {
                let lowered_args = std.ArrayListUnmanaged(Handle(Expression)).empty;
                defer lowered_args.deinit(allocator);
                let i: usize = 0;
                while (i < call.args.items.len) {
                    const is_out_arg = (i == 0 && std.mem.startsWith(u8, name, "atomic")) ||
                        (i == 1 && (std.mem.eql(u8, name, "modf") || std.mem.eql(u8, name, "frexp")));
                    const arg_pos: ExprPos = if (is_out_arg) .Lhs else .Rhs;
                    const arg_low = try lowerHirExpr(allocator, state, ctx, stmt, call.args.items[i], arg_pos, body);
                    try lowered_args.append(allocator, arg_low.handle);
                    i += 1;
                }
                const res = try lowerBuiltinCall(allocator, ctx, name, lowered_args.items, span, body);
                return switch (res) {
                    .Value(h) => LoweredExpr{ handle: h, is_pointer: false, mutable: false },
                    .Void | .NotBuiltin => LoweredExpr{
                        handle: try ctx.addLiteral(allocator, .I32(0), span, body),
                        is_pointer: false,
                        mutable: false,
                    },
                };
            }

            try state.errors.append(allocator, GlslError.semantic("Unknown function call", span));
            const fallback = try ctx.addLiteral(allocator, .I32(0), span, body);
            return LoweredExpr{ handle: fallback, is_pointer: false, mutable: false };
        },
    }
}

/// Lowers a call to a user-defined GLSL function with overload resolution & implicit argument conversion.
fn lowerUserFunctionCall(
    allocator: std.mem.Allocator,
    state: *GlslProgramState,
    ctx: *GlslContext,
    stmt: *const StmtContext,
    decl: *const FunctionDeclaration,
    arg_hirs: []const Handle(HirExpr),
    span: Span,
    body: *Block,
): LoweredExpr! {
    // Lower all arguments (initially as RHS; out/inout pointers handled below)
    let raw_args = std.ArrayListUnmanaged(Handle(Expression)).empty;
    defer raw_args.deinit(allocator);
    let arg_types = ManagedVec<TypeInner>.init(allocator);

    for (ah of arg_hirs) {
        const low = try lowerHirExpr(allocator, state, ctx, stmt, ah, .Rhs, body);
        const val = try ctx.loadIfPointer(allocator, low.handle, span, body);
        try raw_args.append(allocator, val);
        try arg_types.push(try ctx.resolveTypeInner(allocator, val, span));
    }

    // Select best matching overload
    let best_idx: usize? = null;
    let best_rank: u32 = std.math.maxInt(u32);
    let oi: usize = 0;
    while (oi < decl.overloads.items.len) {
        const ov = &decl.overloads.items[oi];
        if (ov.parameters.items.len == arg_hirs.len) {
            let total_rank: u32 = 0;
            let matched = true;
            let pi: usize = 0;
            while (pi < ov.parameters.items.len) {
                const param_inner = state.module.types.get(ov.parameters.items[pi]).inner;
                if (rank := implicitConversionRank(arg_types.items[pi], param_inner, &state.module.types)) {
                    total_rank += rank;
                } else {
                    matched = false;
                    break;
                }
                pi += 1;
            }
            if (matched && total_rank < best_rank) {
                best_rank = total_rank;
                best_idx = oi;
            }
        }
        oi += 1;
    }

    if (best_idx == null) {
        if (decl.overloads.items.len > 0) {
            try state.errors.append(allocator, GlslError.semantic("No matching function overload found", span));
        }
        const fb = try ctx.addLiteral(allocator, .I32(0), span, body);
        return LoweredExpr{ handle: fb, is_pointer: false, mutable: false };
    }
    const chosen_idx = best_idx.?;

    const ov = &decl.overloads.items[chosen_idx];
    let call_res: LoweredExpr = undefined;
    switch (ov.kind) {
        .Call(fn_handle) => {
            let call_args = std.ArrayListUnmanaged(Handle(Expression)).empty;
            errdefer call_args.deinit(allocator);
            let pi: usize = 0;
            while (pi < ov.parameters.items.len) {
                const p_info = ov.parameters_info.items[pi];
                if (p_info.qualifier.isLhs()) {
                    const lhs_low = try lowerHirExpr(allocator, state, ctx, stmt, arg_hirs[pi], .Lhs, body);
                    try call_args.append(allocator, lhs_low.handle);
                } else {
                    let arg_expr = raw_args.items[pi];
                    const param_inner = state.module.types.get(ov.parameters.items[pi]).inner;
                    if (ps := param_inner.scalar()) {
                        arg_expr = try ctx.implicitConversion(allocator, arg_expr, span, ps, body);
                    }
                    try call_args.append(allocator, arg_expr);
                }
                pi += 1;
            }

            try ctx.emitRestart(allocator, body, span);
            let result_expr: Handle(Expression)? = null;
            if (!ov.void) {
                result_expr = try ctx.function.expressions.append(
                    allocator,
                    .CallResult(Function.toRef(fn_handle)),
                    span,
                );
            }
            try body.push(allocator, .Call {
                function: fn_handle,
                arguments: call_args,
                result: result_expr,
            }, span);
            ctx.emitter.start(&ctx.function.expressions);

            if (res := result_expr) {
                call_res = LoweredExpr{ handle: res, is_pointer: false, mutable: false };
            } else {
                const dummy = try ctx.addLiteral(allocator, .I32(0), span, body);
                call_res = LoweredExpr{ handle: dummy, is_pointer: false, mutable: false };
            }
        },
        .Macro => {
            const fb = try ctx.addLiteral(allocator, .I32(0), span, body);
            call_res = LoweredExpr{ handle: fb, is_pointer: false, mutable: false };
        },
    }
    return call_res;
}

/// Lowers GLSL type constructors: scalar casts, vector constructors (with splat & component
/// flattening), matrix constructors (diagonal & column-by-column), struct, array, and combined
/// sampler constructors (`sampler2D(tex, samp)`).
fn lowerTypeConstructor(
    allocator: std.mem.Allocator,
    state: *GlslProgramState,
    ctx: *GlslContext,
    stmt: *const StmtContext,
    ty_handle: Handle(Type),
    arg_hirs: []const Handle(HirExpr),
    span: Span,
    body: *Block,
): Handle(Expression)! {
    const target_inner = state.module.types.get(ty_handle).inner;

    // Combined sampler constructor: `sampler2D(tex, samp)`
    if (target_inner == .Image && arg_hirs.len == 2) {
        const img_low = try lowerHirExpr(allocator, state, ctx, stmt, arg_hirs[0], .Rhs, body);
        const samp_low = try lowerHirExpr(allocator, state, ctx, stmt, arg_hirs[1], .Rhs, body);
        try ctx.registerSamplerPair(allocator, img_low.handle, samp_low.handle);
        return img_low.handle;
    }

    // Zero-argument constructor -> ZeroValue
    if (arg_hirs.len == 0) {
        return ctx.addExpression(allocator, .ZeroValue(ty_handle), span, body);
    }

    // Lower all argument values
    let args = std.ArrayListUnmanaged(Handle(Expression)).empty;
    defer args.deinit(allocator);
    for (ah of arg_hirs) {
        const low = try lowerHirExpr(allocator, state, ctx, stmt, ah, .Rhs, body);
        try args.append(allocator, try ctx.loadIfPointer(allocator, low.handle, span, body));
    }

    let ctor_out: Handle(Expression) = undefined;
    switch (target_inner) {
        .Scalar(target_scalar) => {
            let src = args.items[0];
            const src_inner = try ctx.resolveTypeInner(allocator, src, span);
            if (src_inner == .Vector) {
                src = try ctx.addExpression(allocator, .AccessIndex { base: src, index: 0 }, span, body);
            } else if (src_inner == .Matrix) {
                const col0 = try ctx.addExpression(allocator, .AccessIndex { base: src, index: 0 }, span, body);
                src = try ctx.addExpression(allocator, .AccessIndex { base: col0, index: 0 }, span, body);
            }
            ctor_out = try ctx.explicitConversion(allocator, src, span, target_scalar, body);
        },

        .Vector { size, scalar: target_scalar } => {
            // Single scalar argument -> splat
            let vec_done = false;
            if (args.items.len == 1) {
                const a0 = args.items[0];
                const a0_inner = try ctx.resolveTypeInner(allocator, a0, span);
                if (a0_inner == .Scalar) {
                    const conv = try ctx.explicitConversion(allocator, a0, span, target_scalar, body);
                    ctor_out = try ctx.splat(allocator, conv, size, span, body);
                    vec_done = true;
                } else if (a0_inner == .Vector) {
                    const resized = try ctx.vectorResize(allocator, size, a0, span, body);
                    ctor_out = try ctx.explicitConversion(allocator, resized, span, target_scalar, body);
                    vec_done = true;
                }
            }
            if (!vec_done) {
                // Flatten arguments into components
                let comps = std.ArrayListUnmanaged(Handle(Expression)).empty;
                defer comps.deinit(allocator);
                const needed = size.asUsize();
                for (arg of args.items) {
                    if (comps.items.len >= needed) break;
                    const a_inner = try ctx.resolveTypeInner(allocator, arg, span);
                    const conv = try ctx.explicitConversion(allocator, arg, span, target_scalar, body);
                    switch (a_inner) {
                        .Scalar => try comps.append(allocator, conv),
                        .Vector { size: vs } => {
                            let k: u32 = 0;
                            while (k < vs.asU32() && comps.items.len < needed) {
                                const elem = try ctx.addExpression(allocator, .AccessIndex { base: conv, index: k }, span, body);
                                try comps.append(allocator, elem);
                                k += 1;
                            }
                        },
                        else => try comps.append(allocator, conv),
                    }
                }
                const comp_slice = try unsafe { allocator.dupe(Handle(Expression), comps.items) };
                ctor_out = try ctx.addExpression(allocator, .Compose {
                    ty: ty_handle,
                    components: comp_slice,
                }, span, body);
            }
        },

        .Matrix { columns, rows, scalar: target_scalar } => {
            const col_count = columns.asUsize();
            const row_count = rows.asUsize();
            const col_ty = try ctx.internVector(allocator, rows, target_scalar, span);
            const zero_lit = Literal.zero(target_scalar) ?? .F32(0.0);
            const zero_expr = try ctx.addLiteral(allocator, zero_lit, span, body);

            // Single scalar argument -> diagonal matrix
            let mat_done = false;
            if (args.items.len == 1) {
                const a0 = args.items[0];
                const a0_inner = try ctx.resolveTypeInner(allocator, a0, span);
                if (a0_inner == .Scalar) {
                    const diag = try ctx.explicitConversion(allocator, a0, span, target_scalar, body);
                    let col_exprs = try unsafe { allocator.alloc(Handle(Expression), col_count) };
                    let c: usize = 0;
                    while (c < col_count) {
                        let row_exprs = try unsafe { allocator.alloc(Handle(Expression), row_count) };
                        let r: usize = 0;
                        while (r < row_count) {
                            row_exprs[r] = if (r == c) diag else zero_expr;
                            r += 1;
                        }
                        col_exprs[c] = try ctx.addExpression(allocator, .Compose {
                            ty: col_ty,
                            components: row_exprs,
                        }, span, body);
                        c += 1;
                    }
                    ctor_out = try ctx.addExpression(allocator, .Compose {
                        ty: ty_handle,
                        components: col_exprs,
                    }, span, body);
                    mat_done = true;
                }
            }

            if (!mat_done) {
                // Column vectors or flattened scalars
                let flat = std.ArrayListUnmanaged(Handle(Expression)).empty;
                defer flat.deinit(allocator);
                for (arg of args.items) {
                    const a_inner = try ctx.resolveTypeInner(allocator, arg, span);
                    const conv = try ctx.explicitConversion(allocator, arg, span, target_scalar, body);
                    switch (a_inner) {
                        .Scalar => try flat.append(allocator, conv),
                        .Vector { size: vs } => {
                            let k: u32 = 0;
                            while (k < vs.asU32()) {
                                try flat.append(allocator, try ctx.addExpression(allocator, .AccessIndex { base: conv, index: k }, span, body));
                                k += 1;
                            }
                        },
                        else => try flat.append(allocator, conv),
                    }
                }

                let col_exprs = try unsafe { allocator.alloc(Handle(Expression), col_count) };
                let idx: usize = 0;
                let c: usize = 0;
                while (c < col_count) {
                    let row_exprs = try unsafe { allocator.alloc(Handle(Expression), row_count) };
                    let r: usize = 0;
                    while (r < row_count) {
                        if (idx < flat.items.len) {
                            row_exprs[r] = flat.items[idx];
                            idx += 1;
                        } else {
                            row_exprs[r] = zero_expr;
                        }
                        r += 1;
                    }
                    col_exprs[c] = try ctx.addExpression(allocator, .Compose {
                        ty: col_ty,
                        components: row_exprs,
                    }, span, body);
                    c += 1;
                }
                ctor_out = try ctx.addExpression(allocator, .Compose {
                    ty: ty_handle,
                    components: col_exprs,
                }, span, body);
            }
        },

        .Struct | .Array => {
            const comp_slice = try unsafe { allocator.dupe(Handle(Expression), args.items) };
            ctor_out = try ctx.addExpression(allocator, .Compose {
                ty: ty_handle,
                components: comp_slice,
            }, span, body);
        },

        else => {
            ctor_out = try ctx.addExpression(allocator, .ZeroValue(ty_handle), span, body);
        },
    }
    return ctor_out;
}
