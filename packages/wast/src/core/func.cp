// Core WebAssembly Function, Local, Start, and Tag AST & parsers.
// Ported from crates.io/wast@264.0.0 src/core/func.rs and src/core/tag.rs.

import { Span } from "../error.cp";
import { Id, Index, NameAnnotation } from "../token.cp";
import { Parser } from "../parser.cp";
import {
    ValType,
    TypeUse,
    TagType,
    parseValType,
    parseTypeUse,
} from "./types.cp";
import { Expression, parseExpression } from "./expr.cp";
import {
    InlineExport,
    InlineImport,
    parseInlineExports,
    tryParseInlineImport,
} from "./import_export.cp";

const std = @import("std");

/// A local variable declaration inside a function body.
pub struct Local {
    pub id: Id?,
    pub name: NameAnnotation?,
    pub ty: ValType,
}

/// Whether a `Func` is an inline import or a locally defined function with body.
pub enum FuncKind {
    Import,
    Inline,
}

/// A Core WebAssembly `(func ...)` module field.
pub struct Func {
    pub span: Span,
    pub id: Id?,
    pub name: NameAnnotation?,
    pub exports: InlineExport,
    pub kind: FuncKind,
    pub inline_import: InlineImport?,
    pub ty: TypeUse,
    pub locals: std.ArrayListUnmanaged(Local),
    pub expr: Expression,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.exports.deinit(alloc);
        _.ty.deinit(alloc);
        _.locals.deinit(alloc);
        _.expr.deinit(alloc);
    }
}

/// Parses a `(func ...)` module field body (after `func` keyword).
pub fn parseFuncBody(p: *Parser, span: Span): Func! {
    const alloc = p.alloc();
    const id = try p.tryParseId();
    const name = try p.tryParseNameAnnotation();
    let exports = try parseInlineExports(p);
    errdefer exports.deinit(alloc);

    const inline_imp = try tryParseInlineImport(p);
    let ty = try parseTypeUse(p);
    errdefer ty.deinit(alloc);

    if (inline_imp != null) {
        try p.expectEmpty();
        return Func {
            span: span,
            id: id,
            name: name,
            exports: exports,
            kind: FuncKind.Import,
            inline_import: inline_imp,
            ty: ty,
            locals: std.ArrayListUnmanaged(Local).empty,
            expr: Expression.init(),
        };
    }

    // Parse `(local ...)*` declarations
    let locals = std.ArrayListUnmanaged(Local).empty;
    errdefer locals.deinit(alloc);

    while (p.peek2Keyword("local")) {
        let sub = try p.enterParens();
        * = try sub.parseKeyword("local");
        if (sub.peekId()) {
            const lid = try sub.parseId();
            const lname = try sub.tryParseNameAnnotation();
            const vt = try parseValType(&sub);
            try sub.expectEmpty();
            try locals.append(alloc, Local { id: lid, name: lname, ty: vt });
        } else {
            while (!sub.isEmpty()) {
                const vt = try parseValType(&sub);
                try locals.append(alloc, Local { id: null, name: null, ty: vt });
            }
        }
    }

    const expr = try parseExpression(p);
    return Func {
        span: span,
        id: id,
        name: name,
        exports: exports,
        kind: FuncKind.Inline,
        inline_import: null,
        ty: ty,
        locals: locals,
        expr: expr,
    };
}

/// A Core WebAssembly `(start $func)` module field.
pub struct Start {
    pub span: Span,
    pub func: Index,
}

/// Parses a `(start $func)` module field body (after `start` keyword).
pub fn parseStartBody(p: *Parser, span: Span): Start! {
    const idx = try p.parseIndex();
    try p.expectEmpty();
    return Start { span: span, func: idx };
}

/// Whether a `Tag` is an inline import or a locally defined tag.
pub enum TagKind {
    Import,
    Inline,
}

/// A Core WebAssembly Exception Handling `(tag ...)` module field.
pub struct Tag {
    pub span: Span,
    pub id: Id?,
    pub name: NameAnnotation?,
    pub exports: InlineExport,
    pub kind: TagKind,
    pub inline_import: InlineImport?,
    pub ty: TagType,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.exports.deinit(alloc);
        _.ty.deinit(alloc);
    }
}

/// Parses a `(tag ...)` module field body (after `tag` keyword).
pub fn parseTagBody(p: *Parser, span: Span): Tag! {
    const alloc = p.alloc();
    const id = try p.tryParseId();
    const name = try p.tryParseNameAnnotation();
    let exports = try parseInlineExports(p);
    errdefer exports.deinit(alloc);

    const inline_imp = try tryParseInlineImport(p);
    const ty = try parseTypeUse(p);
    try p.expectEmpty();

    return Tag {
        span: span,
        id: id,
        name: name,
        exports: exports,
        kind: if (inline_imp != null) TagKind.Import else TagKind.Inline,
        inline_import: inline_imp,
        ty: TagType { ty: ty },
    };
}
