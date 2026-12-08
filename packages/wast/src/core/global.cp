// Core WebAssembly Global AST & parser.
// Ported from crates.io/wast@264.0.0 src/core/global.rs.

import { Span } from "../error.cp";
import { Id, NameAnnotation } from "../token.cp";
import { Parser } from "../parser.cp";
import { GlobalType, parseGlobalType } from "./types.cp";
import { Expression, parseExpression } from "./expr.cp";
import {
    InlineExport,
    InlineImport,
    parseInlineExports,
    tryParseInlineImport,
} from "./import_export.cp";

const std = @import("std");

/// Whether a `Global` is an inline import or a locally defined global with initializer expression.
pub enum GlobalKind {
    Import,
    Inline,
}

/// A Core WebAssembly `(global ...)` module field.
pub struct Global {
    pub span: Span,
    pub id: Id?,
    pub name: NameAnnotation?,
    pub exports: InlineExport,
    pub kind: GlobalKind,
    pub inline_import: InlineImport?,
    pub ty: GlobalType,
    pub init_expr: Expression,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.exports.deinit(alloc);
        _.init_expr.deinit(alloc);
    }
}

/// Parses a `(global ...)` module field body (after `global` keyword).
pub fn parseGlobalBody(p: *Parser, span: Span): Global! {
    const alloc = p.alloc();
    const id = try p.tryParseId();
    const name = try p.tryParseNameAnnotation();
    let exports = try parseInlineExports(p);
    errdefer exports.deinit(alloc);

    const inline_imp = try tryParseInlineImport(p);
    const ty = try parseGlobalType(p);

    if (inline_imp != null) {
        try p.expectEmpty();
        return Global {
            span: span,
            id: id,
            name: name,
            exports: exports,
            kind: GlobalKind.Import,
            inline_import: inline_imp,
            ty: ty,
            init_expr: Expression.init(),
        };
    }

    const init_expr = try parseExpression(p);
    return Global {
        span: span,
        id: id,
        name: name,
        exports: exports,
        kind: GlobalKind.Inline,
        inline_import: null,
        ty: ty,
        init_expr: init_expr,
    };
}
