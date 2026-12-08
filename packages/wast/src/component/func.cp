// WebAssembly Component Model Canonical ABI (`canon lift`, `canon lower`, `canon resource.*`,
// `canon task.*`, `canon stream.*`, `canon future.*`) and `ComponentFunc` AST & parsers.
// Ported from crates.io/wast@264.0.0 src/component/func.rs.

import { Span } from "../error.cp";
import { Id, Index } from "../token.cp";
import { Parser } from "../parser.cp";
import { ComponentTypeUse, parseComponentTypeUse } from "./types.cp";

const std = @import("std");

/// String encoding canonical option.
pub enum StringEncoding {
    Utf8,
    Utf16,
    CompactUtf16,
}

/// Discriminant for a Canonical ABI option (`CanonOpt`).
pub enum CanonOptKind {
    StringUtf8,
    StringUtf16,
    StringLatin1Utf16,
    Memory,
    Realloc,
    PostReturn,
    Async,
    Callback,
    CoreType,
    Gc,
}

/// A single Canonical ABI option on `canon lift` / `canon lower`.
pub struct CanonOpt {
    pub kind: CanonOptKind,
    pub index: Index,

    pub static fn simple(kind: CanonOptKind): CanonOpt {
        return CanonOpt {
            kind: kind,
            index: Index.fromNum(0, Span.zero()),
        };
    }

    pub static fn withIndex(kind: CanonOptKind, idx: Index): CanonOpt {
        return CanonOpt {
            kind: kind,
            index: idx,
        };
    }
}

/// Discriminant for a Canonical ABI intrinsic (`CanonicalFunc`).
pub enum CanonicalFuncKind {
    Lift,
    Lower,
    ResourceNew,
    ResourceDrop,
    ResourceRep,
    ThreadSpawnRef,
    ThreadSpawnIndirect,
    ThreadAvailableParallelism,
    BackpressureSet,
    TaskReturn,
    ContextGet,
    ContextSet,
    StreamNew,
    StreamRead,
    StreamWrite,
    StreamDropReadable,
    StreamDropWritable,
    FutureNew,
    FutureRead,
    FutureWrite,
    FutureDropReadable,
    FutureDropWritable,
    ErrorContextNew,
    ErrorContextDebugMessage,
    ErrorContextDrop,
}

/// A Component Model `(canon ...)` definition.
pub struct CanonicalFunc {
    pub span: Span,
    pub id: Id?,
    pub kind: CanonicalFuncKind,
    pub func_idx: Index,
    pub ty_idx: Index,
    pub ty_use: ComponentTypeUse,
    pub opts: std.ArrayListUnmanaged(CanonOpt),
    pub ctx_slot: u32,
    pub is_async: bool,

    pub static fn init(span: Span, id: Id?, kind: CanonicalFuncKind): CanonicalFunc {
        return CanonicalFunc {
            span: span,
            id: id,
            kind: kind,
            func_idx: Index.fromNum(0, span),
            ty_idx: Index.fromNum(0, span),
            ty_use: ComponentTypeUse.empty(),
            opts: std.ArrayListUnmanaged(CanonOpt).empty,
            ctx_slot: 0,
            is_async: false,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.ty_use.deinit(alloc);
        _.opts.deinit(alloc);
    }
}

/// Parses zero or more canonical options (`string-encoding=...`, `(memory $m)`, `(realloc $f)`, `(post-return $f)`, `async`, `(callback $f)`, `(core-type $t)`).
pub fn parseCanonOpts(p: *Parser, opts: *std.ArrayListUnmanaged(CanonOpt)): void! {
    const alloc = p.alloc();
    while (!p.isEmpty()) {
        if (p.tryParseKeyword("string-encoding=utf8")) {
            try opts.append(alloc, CanonOpt.simple(CanonOptKind.StringUtf8));
        } else if (p.tryParseKeyword("string-encoding=utf16")) {
            try opts.append(alloc, CanonOpt.simple(CanonOptKind.StringUtf16));
        } else if (p.tryParseKeyword("string-encoding=latin1+utf16")) {
            try opts.append(alloc, CanonOpt.simple(CanonOptKind.StringLatin1Utf16));
        } else if (p.tryParseKeyword("async")) {
            try opts.append(alloc, CanonOpt.simple(CanonOptKind.Async));
        } else if (p.tryParseKeyword("gc")) {
            try opts.append(alloc, CanonOpt.simple(CanonOptKind.Gc));
        } else if (p.peek2Keyword("memory")) {
            let sub = try p.enterParens();
            * = try sub.parseKeyword("memory");
            const idx = try sub.parseIndex();
            try sub.expectEmpty();
            try opts.append(alloc, CanonOpt.withIndex(CanonOptKind.Memory, idx));
        } else if (p.peek2Keyword("realloc")) {
            let sub = try p.enterParens();
            * = try sub.parseKeyword("realloc");
            const idx = try sub.parseIndex();
            try sub.expectEmpty();
            try opts.append(alloc, CanonOpt.withIndex(CanonOptKind.Realloc, idx));
        } else if (p.peek2Keyword("post-return")) {
            let sub = try p.enterParens();
            * = try sub.parseKeyword("post-return");
            const idx = try sub.parseIndex();
            try sub.expectEmpty();
            try opts.append(alloc, CanonOpt.withIndex(CanonOptKind.PostReturn, idx));
        } else if (p.peek2Keyword("callback")) {
            let sub = try p.enterParens();
            * = try sub.parseKeyword("callback");
            const idx = try sub.parseIndex();
            try sub.expectEmpty();
            try opts.append(alloc, CanonOpt.withIndex(CanonOptKind.Callback, idx));
        } else if (p.peek2Keyword("core-type")) {
            let sub = try p.enterParens();
            * = try sub.parseKeyword("core-type");
            const idx = try sub.parseIndex();
            try sub.expectEmpty();
            try opts.append(alloc, CanonOpt.withIndex(CanonOptKind.CoreType, idx));
        } else {
            break;
        }
    }
}

/// Parses a `(canon ...)` component field body (after `canon` keyword).
pub fn parseCanonBody(p: *Parser, span: Span): CanonicalFunc! {
    const alloc = p.alloc();
    const kw = try p.parseAnyKeyword();

    if (std.mem.eql(u8, kw, "lift")) {
        let cf = CanonicalFunc.init(span, null, CanonicalFuncKind.Lift);
        errdefer cf.deinit(alloc);
        let fsub = try p.enterParens();
        * = try fsub.parseKeyword("core");
        * = try fsub.parseKeyword("func");
        cf.func_idx = try fsub.parseIndex();
        try fsub.expectEmpty();
        try parseCanonOpts(p, &cf.opts);
        // Trailing `(func [$id] (type $t) ...)`
        if (p.peek2Keyword("func")) {
            let fn_sub = try p.enterParens();
            * = try fn_sub.parseKeyword("func");
            cf.id = try fn_sub.tryParseId();
            cf.ty_use = try parseComponentTypeUse(&fn_sub);
            try fn_sub.expectEmpty();
        }
        try p.expectEmpty();
        return cf;
    }

    if (std.mem.eql(u8, kw, "lower")) {
        let cf = CanonicalFunc.init(span, null, CanonicalFuncKind.Lower);
        errdefer cf.deinit(alloc);
        let fsub = try p.enterParens();
        * = try fsub.parseKeyword("func");
        cf.func_idx = try fsub.parseIndex();
        try fsub.expectEmpty();
        try parseCanonOpts(p, &cf.opts);
        // Trailing `(core func [$id])`
        if (p.peek2Keyword("core")) {
            let csub = try p.enterParens();
            * = try csub.parseKeyword("core");
            * = try csub.parseKeyword("func");
            cf.id = try csub.tryParseId();
            try csub.expectEmpty();
        }
        try p.expectEmpty();
        return cf;
    }

    if (std.mem.eql(u8, kw, "resource.new")) {
        let cf = CanonicalFunc.init(span, null, CanonicalFuncKind.ResourceNew);
        cf.ty_idx = try p.parseIndex();
        if (p.peek2Keyword("core")) {
            let csub = try p.enterParens();
            * = try csub.parseKeyword("core");
            * = try csub.parseKeyword("func");
            cf.id = try csub.tryParseId();
            try csub.expectEmpty();
        }
        try p.expectEmpty();
        return cf;
    }

    if (std.mem.eql(u8, kw, "resource.drop")) {
        let cf = CanonicalFunc.init(span, null, CanonicalFuncKind.ResourceDrop);
        cf.ty_idx = try p.parseIndex();
        if (p.tryParseKeyword("async")) {
            cf.is_async = true;
        }
        if (p.peek2Keyword("core")) {
            let csub = try p.enterParens();
            * = try csub.parseKeyword("core");
            * = try csub.parseKeyword("func");
            cf.id = try csub.tryParseId();
            try csub.expectEmpty();
        }
        try p.expectEmpty();
        return cf;
    }

    if (std.mem.eql(u8, kw, "resource.rep")) {
        let cf = CanonicalFunc.init(span, null, CanonicalFuncKind.ResourceRep);
        cf.ty_idx = try p.parseIndex();
        if (p.peek2Keyword("core")) {
            let csub = try p.enterParens();
            * = try csub.parseKeyword("core");
            * = try csub.parseKeyword("func");
            cf.id = try csub.tryParseId();
            try csub.expectEmpty();
        }
        try p.expectEmpty();
        return cf;
    }

    if (std.mem.eql(u8, kw, "context.get") || std.mem.eql(u8, kw, "context.set")) {
        const is_get = std.mem.eql(u8, kw, "context.get");
        let cf = CanonicalFunc.init(span, null, if (is_get) CanonicalFuncKind.ContextGet else CanonicalFuncKind.ContextSet);
        * = try p.parseKeyword("i32");
        cf.ctx_slot = try p.parseU32();
        if (p.peek2Keyword("core")) {
            let csub = try p.enterParens();
            * = try csub.parseKeyword("core");
            * = try csub.parseKeyword("func");
            cf.id = try csub.tryParseId();
            try csub.expectEmpty();
        }
        try p.expectEmpty();
        return cf;
    }

    if (std.mem.eql(u8, kw, "stream.new") || std.mem.eql(u8, kw, "future.new")) {
        const is_stream = std.mem.eql(u8, kw, "stream.new");
        let cf = CanonicalFunc.init(span, null, if (is_stream) CanonicalFuncKind.StreamNew else CanonicalFuncKind.FutureNew);
        cf.ty_idx = try p.parseIndex();
        if (p.peek2Keyword("core")) {
            let csub = try p.enterParens();
            * = try csub.parseKeyword("core");
            * = try csub.parseKeyword("func");
            cf.id = try csub.tryParseId();
            try csub.expectEmpty();
        }
        try p.expectEmpty();
        return cf;
    }

    p.fail("unknown canonical ABI intrinsic");
    return error.UnexpectedToken;
}
