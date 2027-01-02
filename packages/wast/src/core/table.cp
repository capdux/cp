// Core WebAssembly Table & Element Segment AST & parsers.
// Ported from crates.io/wast@264.0.0 src/core/table.rs.

import { Span } from "../error.cp";
import { Id, Index, NameAnnotation, TokenKind } from "../token.cp";
import { Parser } from "../parser.cp";
import {
    RefType,
    TableType,
    Limits,
    parseRefType,
    parseTableType,
} from "./types.cp";
import { Expression, Instruction, InstrKind, parseExpression } from "./expr.cp";
import {
    InlineExport,
    InlineImport,
    parseInlineExports,
    tryParseInlineImport,
} from "./import_export.cp";

const std = @import("std");
import { ManagedVec } from "cap:col";

/// Payload format for an element segment (either function indices or constant expressions).
pub enum ElemPayloadKind {
    Indices,
    Exprs,
}

/// Element segment payload items.
pub struct ElemPayload {
    pub kind: ElemPayloadKind,
    pub elem_ty: RefType,
    pub indices: ManagedVec<Index>,
    pub exprs: ManagedVec<Expression>,

    pub static fn initIndices(): ElemPayload {
        return ElemPayload {
            kind: ElemPayloadKind.Indices,
            elem_ty: RefType.funcref(),
            indices: ManagedVec<Index>.init(std.heap.page_allocator),
            exprs: ManagedVec<Expression>.init(std.heap.page_allocator),
        };
    }

    pub static fn initExprs(ty: RefType): ElemPayload {
        return ElemPayload {
            kind: ElemPayloadKind.Exprs,
            elem_ty: ty,
            indices: ManagedVec<Index>.init(std.heap.page_allocator),
            exprs: ManagedVec<Expression>.init(std.heap.page_allocator),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.indices.deinit();
        let i: usize = 0;
        while (i < _.exprs.items.len) {
            _.exprs.items[i].deinit(alloc);
            i += 1;
        }
        _.exprs.deinit();
    }

    pub fn len(): usize {
        if (_.kind == ElemPayloadKind.Indices) return _.indices.items.len;
        return _.exprs.items.len;
    }
}

/// Whether an element segment is passive, declarative, or active (targeting a table + offset).
pub enum ElemKind {
    Passive,
    Declarative,
    Active,
}

/// A Core WebAssembly `(elem ...)` module field.
pub struct Elem {
    pub span: Span,
    pub id: Id?,
    pub name: NameAnnotation?,
    pub kind: ElemKind,
    pub table: Index,
    pub has_explicit_table: bool,
    pub offset: Expression,
    pub payload: ElemPayload,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.offset.deinit(alloc);
        _.payload.deinit(alloc);
    }
}

/// Whether a `Table` is an inline import, a normal definition, or has inline element initialization.
pub enum TableKind {
    Import,
    Normal,
    InlineElem,
}

/// A Core WebAssembly `(table ...)` module field.
pub struct Table {
    pub span: Span,
    pub id: Id?,
    pub name: NameAnnotation?,
    pub exports: InlineExport,
    pub kind: TableKind,
    pub inline_import: InlineImport?,
    pub ty: TableType,
    pub init_expr: Expression?,
    pub inline_elem: ElemPayload?,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.exports.deinit(alloc);
        if (_.init_expr != null) {
            _.init_expr.?.deinit(alloc);
            _.init_expr = null;
        }
        if (_.inline_elem != null) {
            _.inline_elem.?.deinit(alloc);
            _.inline_elem = null;
        }
    }
}

/// Parses a `(table ...)` module field body (after `table` keyword).
pub fn parseTableBody(p: *Parser, span: Span): Table! {
    const alloc = p.alloc();
    const id = try p.tryParseId();
    const name = try p.tryParseNameAnnotation();
    let exports = try parseInlineExports(p);
    errdefer exports.deinit(alloc);

    const inline_imp = try tryParseInlineImport(p);
    if (inline_imp != null) {
        const ty = try parseTableType(p);
        try p.expectEmpty();
        return Table {
            span: span,
            id: id,
            name: name,
            exports: exports,
            kind: TableKind.Import,
            inline_import: inline_imp,
            ty: ty,
            init_expr: null,
            inline_elem: null,
        };
    }

    // Check for inline elem shorthand: `(table $t funcref (elem ...))` or `(table $t i64 funcref (elem ...))`
    let is_64: bool = false;
    let is_inline_elem: bool = false;
    if (p.peekKeyword("i64") && !p.peekInteger()) {
        // Could be `i64 10 funcref` or `i64 funcref (elem ...)`
        if (tok1 := p.peekTokenAt(1)) {
            if (tok1.kind != TokenKind.Integer) {
                is_64 = true;
                * = try p.parseKeyword("i64");
                is_inline_elem = true;
            }
        }
    } else if (!p.peekInteger() && !p.peekKeyword("i32") && !p.peekKeyword("i64")) {
        is_inline_elem = true;
    }

    if (is_inline_elem) {
        const elem_ty = try parseRefType(p);
        let esub = try p.enterParens();
        * = try esub.parseKeyword("elem");
        let payload = try parseElemPayload(&esub, elem_ty);
        errdefer payload.deinit(alloc);
        try esub.expectEmpty();
        try p.expectEmpty();
        const cnt: u64 = @as(u64, @intCast(payload.len()));
        let lim = Limits.init(cnt, cnt);
        lim.is_64 = is_64;
        return Table {
            span: span,
            id: id,
            name: name,
            exports: exports,
            kind: TableKind.InlineElem,
            inline_import: null,
            ty: TableType { limits: lim, elem: elem_ty },
            init_expr: null,
            inline_elem: payload,
        };
    }

    const ty = try parseTableType(p);
    let init_expr: Expression? = null;
    if (!p.isEmpty()) {
        init_expr = try parseExpression(p);
    }
    return Table {
        span: span,
        id: id,
        name: name,
        exports: exports,
        kind: TableKind.Normal,
        inline_import: null,
        ty: ty,
        init_expr: init_expr,
        inline_elem: null,
    };
}

/// Parses an element segment payload (list of `$func` indices or `(item expr)` / `(ref.func ...)` expressions).
pub fn parseElemPayload(p: *Parser, default_ty: RefType): ElemPayload! {
    const alloc = p.alloc();

    // Explicit `func $f1 $f2 ...`
    if (p.tryParseKeyword("func")) {
        let pay = ElemPayload.initIndices();
        pay.indices.alloc = alloc;
        errdefer pay.deinit(alloc);
        while (!p.isEmpty()) {
            try pay.indices.push(try p.parseIndex());
        }
        return pay;
    }

    // If next token is an index (MVP abbreviated form), parse indices
    if (p.peekIndex()) {
        let pay = ElemPayload.initIndices();
        pay.indices.alloc = alloc;
        errdefer pay.deinit(alloc);
        while (!p.isEmpty()) {
            try pay.indices.push(try p.parseIndex());
        }
        return pay;
    }

    // Otherwise, expression list with optional leading ref type
    let elem_ty = default_ty;
    if (p.peek2Keyword("ref")
        || p.peekKeyword("funcref")
        || p.peekKeyword("externref")
        || p.peekKeyword("anyref")
        || p.peekKeyword("eqref")
        || p.peekKeyword("i31ref")
        || p.peekKeyword("structref")
        || p.peekKeyword("arrayref")
        || p.peekKeyword("exnref"))
    {
        elem_ty = try parseRefType(p);
    }

    let pay = ElemPayload.initExprs(elem_ty);
    pay.exprs.alloc = alloc;
    errdefer pay.deinit(alloc);
    while (!p.isEmpty()) {
        if (p.peek2Keyword("item")) {
            let isub = try p.enterParens();
            * = try isub.parseKeyword("item");
            const e = try parseExpression(&isub);
            try pay.exprs.push(e);
        } else if (p.peekLParen()) {
            let isub = try p.enterParens();
            // Folded single init instruction like `(ref.func $f)` or `(ref.null func)`
            // Re-wrap by parsing a folded expression
            let expr = Expression.init();
            expr.instrs.alloc = alloc;
            errdefer expr.deinit(alloc);
            // Parse the single instruction inside parens
            const inst = try parseSingleElemExpr(&isub);
            try expr.instrs.push(inst);
            try pay.exprs.push(expr);
        } else {
            p.fail("expected element item expression");
            return error.UnexpectedToken;
        }
    }
    return pay;
}

fn parseSingleElemExpr(p: *Parser): Instruction! {
    let expr = try parseExpression(p);
    defer expr.instrs.deinit();
    if (expr.instrs.items.len == 0) {
        p.fail("empty element expression");
        return error.UnexpectedToken;
    }
    const first = expr.instrs.items[0];
    // Clean up any extra instructions if present
    let i: usize = 1;
    while (i < expr.instrs.items.len) {
        expr.instrs.items[i].deinit(p.alloc());
        i += 1;
    }
    return first;
}

/// Parses an `(elem ...)` module field body (after `elem` keyword).
pub fn parseElemBody(p: *Parser, span: Span): Elem! {
    const alloc = p.alloc();
    const id = try p.tryParseId();
    const name = try p.tryParseNameAnnotation();

    if (p.tryParseKeyword("declare")) {
        const pay = try parseElemPayload(p, RefType.funcref());
        return Elem {
            span: span,
            id: id,
            name: name,
            kind: ElemKind.Declarative,
            table: Index.fromNum(0, span),
            has_explicit_table: false,
            offset: Expression.init(),
            payload: pay,
        };
    }

    // Active form: optional `(table $idx)` + `(offset expr)` or bare `(i32.const ...)`
    let table_idx = Index.fromNum(0, span);
    let has_table: bool = false;
    let is_active: bool = false;
    let offset_expr = Expression.init();
    errdefer offset_expr.deinit(alloc);

    if (p.peek2Keyword("table")) {
        let tsub = try p.enterParens();
        * = try tsub.parseKeyword("table");
        table_idx = try tsub.parseIndex();
        try tsub.expectEmpty();
        has_table = true;
        is_active = true;
    } else if (p.peekIndex() && (p.peek2Keyword("offset") || p.peekLParen())) {
        // Legacy `(elem 0 (offset ...) ...)` syntax: only if followed by `(`
        if (tok1 := p.peekTokenAt(1)) {
            if (tok1.kind == TokenKind.LParen) {
                table_idx = try p.parseIndex();
                has_table = true;
                is_active = true;
            }
        }
    }

    if (p.peek2Keyword("offset")) {
        let osub = try p.enterParens();
        * = try osub.parseKeyword("offset");
        offset_expr = try parseExpression(&osub);
        is_active = true;
    } else if (is_active || (p.peekLParen() && !p.peek2Keyword("item") && !p.peek2Keyword("ref") && !p.peek2Keyword("ref.func") && !p.peek2Keyword("ref.null"))) {
        // Shorthand active offset expression like `(i32.const 0)`
        let osub = try p.enterParens();
        offset_expr = try parseExpression(&osub);
        is_active = true;
    }

    const pay = try parseElemPayload(p, RefType.funcref());
    return Elem {
        span: span,
        id: id,
        name: name,
        kind: if (is_active) ElemKind.Active else ElemKind.Passive,
        table: table_idx,
        has_explicit_table: has_table,
        offset: offset_expr,
        payload: pay,
    };
}
