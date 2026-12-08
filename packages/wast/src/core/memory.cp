// Core WebAssembly Memory & Data Segment AST & parsers.
// Ported from crates.io/wast@264.0.0 src/core/memory.rs.

import { Span } from "../error.cp";
import { Id, Index, NameAnnotation, TokenKind } from "../token.cp";
import { Parser } from "../parser.cp";
import { MemoryType, Limits, parseMemoryType } from "./types.cp";
import { Expression, parseExpression } from "./expr.cp";
import {
    InlineExport,
    InlineImport,
    parseInlineExports,
    tryParseInlineImport,
} from "./import_export.cp";

const std = @import("std");

/// Whether a `Memory` is an inline import, a normal definition, or has inline data initialization.
pub enum MemoryKind {
    Import,
    Normal,
    InlineData,
}

/// A Core WebAssembly `(memory ...)` module field.
pub struct Memory {
    pub span: Span,
    pub id: Id?,
    pub name: NameAnnotation?,
    pub exports: InlineExport,
    pub kind: MemoryKind,
    pub inline_import: InlineImport?,
    pub ty: MemoryType,
    pub inline_data: std.ArrayListUnmanaged([]const u8),

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.exports.deinit(alloc);
        _.inline_data.deinit(alloc);
    }
}

/// Whether a `Data` segment is passive or active (targeting a memory + offset).
pub enum DataKind {
    Passive,
    Active,
}

/// A Core WebAssembly `(data ...)` module field.
pub struct Data {
    pub span: Span,
    pub id: Id?,
    pub name: NameAnnotation?,
    pub kind: DataKind,
    pub memory: Index,
    pub has_explicit_memory: bool,
    pub offset: Expression,
    pub data: std.ArrayListUnmanaged([]const u8),

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.offset.deinit(alloc);
        _.data.deinit(alloc);
    }

    pub fn totalByteLen(): usize {
        let total: usize = 0;
        for (chunk of _.data.items) {
            total += chunk.len;
        }
        return total;
    }
}

/// Parses a `(memory ...)` module field body (after `memory` keyword).
pub fn parseMemoryBody(p: *Parser, span: Span): Memory! {
    const alloc = p.alloc();
    const id = try p.tryParseId();
    const name = try p.tryParseNameAnnotation();
    let exports = try parseInlineExports(p);
    errdefer exports.deinit(alloc);

    const inline_imp = try tryParseInlineImport(p);
    if (inline_imp != null) {
        const ty = try parseMemoryType(p);
        try p.expectEmpty();
        return Memory {
            span: span,
            id: id,
            name: name,
            exports: exports,
            kind: MemoryKind.Import,
            inline_import: inline_imp,
            ty: ty,
            inline_data: std.ArrayListUnmanaged([]const u8).empty,
        };
    }

    // Check for inline data shorthand: `(memory $m [i64] (data "hello" ...))`
    let is_64: bool = false;
    let has_inline_data: bool = false;
    if (p.peek2Keyword("data")) {
        has_inline_data = true;
    } else if (p.peekKeyword("i64")) {
        if (tok1 := p.peekTokenAt(1)) {
            if (tok1.kind == TokenKind.LParen) {
                is_64 = true;
                * = try p.parseKeyword("i64");
                has_inline_data = true;
            }
        }
    } else if (p.peekKeyword("i32")) {
        if (tok1 := p.peekTokenAt(1)) {
            if (tok1.kind == TokenKind.LParen) {
                * = try p.parseKeyword("i32");
                has_inline_data = true;
            }
        }
    }

    if (has_inline_data) {
        let dsub = try p.enterParens();
        * = try dsub.parseKeyword("data");
        let chunks = std.ArrayListUnmanaged([]const u8).empty;
        errdefer chunks.deinit(alloc);
        let total_bytes: u64 = 0;
        while (!dsub.isEmpty()) {
            const bytes = try dsub.parseStringBytes();
            total_bytes += @as(u64, @intCast(bytes.len));
            try chunks.append(alloc, bytes);
        }
        try p.expectEmpty();
        const page_size: u64 = 65536;
        const pages = (total_bytes + page_size - 1) / page_size;
        let lim = Limits.init(pages, pages);
        lim.is_64 = is_64;
        return Memory {
            span: span,
            id: id,
            name: name,
            exports: exports,
            kind: MemoryKind.InlineData,
            inline_import: null,
            ty: MemoryType { limits: lim },
            inline_data: chunks,
        };
    }

    const ty = try parseMemoryType(p);
    try p.expectEmpty();
    return Memory {
        span: span,
        id: id,
        name: name,
        exports: exports,
        kind: MemoryKind.Normal,
        inline_import: null,
        ty: ty,
        inline_data: std.ArrayListUnmanaged([]const u8).empty,
    };
}

/// Parses a `(data ...)` module field body (after `data` keyword).
pub fn parseDataBody(p: *Parser, span: Span): Data! {
    const alloc = p.alloc();
    const id = try p.tryParseId();
    const name = try p.tryParseNameAnnotation();

    let memory_idx = Index.fromNum(0, span);
    let has_mem: bool = false;
    let is_active: bool = false;
    let offset_expr = Expression.init();
    errdefer offset_expr.deinit(alloc);

    if (p.peek2Keyword("memory")) {
        let msub = try p.enterParens();
        * = try msub.parseKeyword("memory");
        memory_idx = try msub.parseIndex();
        try msub.expectEmpty();
        has_mem = true;
        is_active = true;
    } else if (p.peekIndex()) {
        // Legacy `(data 0 (offset ...) "...")`
        memory_idx = try p.parseIndex();
        has_mem = true;
        is_active = true;
    }

    if (p.peek2Keyword("offset")) {
        let osub = try p.enterParens();
        * = try osub.parseKeyword("offset");
        offset_expr = try parseExpression(&osub);
        is_active = true;
    } else if (p.peekLParen()) {
        // Shorthand `(data (i32.const 0) "hello")`
        let osub = try p.enterParens();
        offset_expr = try parseExpression(&osub);
        is_active = true;
    }

    let chunks = std.ArrayListUnmanaged([]const u8).empty;
    errdefer chunks.deinit(alloc);
    while (!p.isEmpty()) {
        const bytes = try p.parseStringBytes();
        try chunks.append(alloc, bytes);
    }

    return Data {
        span: span,
        id: id,
        name: name,
        kind: if (is_active) DataKind.Active else DataKind.Passive,
        memory: memory_idx,
        has_explicit_memory: has_mem,
        offset: offset_expr,
        data: chunks,
    };
}
