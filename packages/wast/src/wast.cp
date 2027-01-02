// WebAssembly spec test script (`*.wast`) directives, assertions, and values AST & parser.
// Ported from crates.io/wast@264.0.0 src/wast.rs, src/core/wast.rs, and src/component/wast.rs.

import { Span } from "./error.cp";
import {
    Id,
    Float32,
    Float64,
    NanPatternF32,
    NanPatternF64,
    V128Const,
} from "./token.cp";
import { Parser } from "./parser.cp";
import { HeapType, HeapTypeKind, parseHeapType } from "./core/types.cp";
import { parseV128Const } from "./core/expr_simd.cp";
import { Module, parseModuleAfterKeyword } from "./core/module.cp";
import {
    Component,
    Wat,
    WatKind,
    parseComponentAfterKeyword,
    parseWatDoc,
} from "./component/component.cp";
import { ManagedVec } from "cap:col";

const std = @import("std");

/// Core WAST argument value (used in `(invoke "f" (i32.const 1) ...)`).
pub enum WastArgCoreKind {
    I32,
    I64,
    F32,
    F64,
    V128,
    RefNull,
    RefExtern,
    RefHost,
}

/// A core WebAssembly argument passed to a WAST `invoke` action.
pub struct WastArgCore {
    pub kind: WastArgCoreKind,
    pub i32_val: i32,
    pub i64_val: i64,
    pub f32_val: Float32,
    pub f64_val: Float64,
    pub v128_val: V128Const,
    pub heap_type: HeapType,
    pub host_id: u32,

    pub static fn i32Val(v: i32): WastArgCore {
        return WastArgCore {
            kind: WastArgCoreKind.I32,
            i32_val: v,
            i64_val: 0,
            f32_val: Float32.fromBits(0),
            f64_val: Float64.fromBits(0),
            v128_val: V128Const.zero(),
            heap_type: HeapType.abstract(HeapTypeKind.Func),
            host_id: 0,
        };
    }

    pub static fn i64Val(v: i64): WastArgCore {
        let a = WastArgCore.i32Val(0);
        a.kind = WastArgCoreKind.I64;
        a.i64_val = v;
        return a;
    }

    pub static fn f32Val(v: Float32): WastArgCore {
        let a = WastArgCore.i32Val(0);
        a.kind = WastArgCoreKind.F32;
        a.f32_val = v;
        return a;
    }

    pub static fn f64Val(v: Float64): WastArgCore {
        let a = WastArgCore.i32Val(0);
        a.kind = WastArgCoreKind.F64;
        a.f64_val = v;
        return a;
    }

    pub static fn v128Val(v: V128Const): WastArgCore {
        let a = WastArgCore.i32Val(0);
        a.kind = WastArgCoreKind.V128;
        a.v128_val = v;
        return a;
    }
}

/// Core WAST expected return value (used in `(assert_return ... (i32.const 3))`).
pub enum WastRetCoreKind {
    I32,
    I64,
    F32,
    F64,
    V128,
    RefNull,
    RefExtern,
    RefHost,
    RefFunc,
    RefAny,
    RefEq,
    RefArray,
    RefStruct,
    RefI31,
    RefExn,
    Either,
}

/// A core WebAssembly expected return value in WAST `assert_return`.
pub struct WastRetCore {
    pub kind: WastRetCoreKind,
    pub i32_val: i32,
    pub i64_val: i64,
    pub f32_pat: NanPatternF32,
    pub f64_pat: NanPatternF64,
    pub v128_val: V128Const,
    pub heap_type: HeapType,
    pub host_id: u32?,

    pub static fn i32Val(v: i32): WastRetCore {
        return WastRetCore {
            kind: WastRetCoreKind.I32,
            i32_val: v,
            i64_val: 0,
            f32_pat: NanPatternF32.value(Float32.fromBits(0)),
            f64_pat: NanPatternF64.value(Float64.fromBits(0)),
            v128_val: V128Const.zero(),
            heap_type: HeapType.abstract(HeapTypeKind.Func),
            host_id: null,
        };
    }

    pub static fn i64Val(v: i64): WastRetCore {
        let r = WastRetCore.i32Val(0);
        r.kind = WastRetCoreKind.I64;
        r.i64_val = v;
        return r;
    }

    pub static fn f32Pat(p: NanPatternF32): WastRetCore {
        let r = WastRetCore.i32Val(0);
        r.kind = WastRetCoreKind.F32;
        r.f32_pat = p;
        return r;
    }

    pub static fn f64Pat(p: NanPatternF64): WastRetCore {
        let r = WastRetCore.i32Val(0);
        r.kind = WastRetCoreKind.F64;
        r.f64_pat = p;
        return r;
    }

    pub static fn v128Val(v: V128Const): WastRetCore {
        let r = WastRetCore.i32Val(0);
        r.kind = WastRetCoreKind.V128;
        r.v128_val = v;
        return r;
    }
}

/// A quoted or inline WAT module/component in a WAST directive.
pub enum QuoteWatKind {
    Wat,
    QuoteModule,
    QuoteComponent,
}

/// Either a parsed `Wat` or raw source text chunks (`(module quote "...")`).
pub struct QuoteWat {
    pub kind: QuoteWatKind,
    pub span: Span,
    pub wat: Wat?,
    pub quote_chunks: ManagedVec<[]const u8>,

    pub static fn fromWat(span: Span, w: Wat): QuoteWat {
        return QuoteWat {
            kind: QuoteWatKind.Wat,
            span: span,
            wat: w,
            quote_chunks: ManagedVec<[]const u8>.init(std.heap.page_allocator),
        };
    }

    pub static fn initQuote(span: Span, is_comp: bool): QuoteWat {
        return QuoteWat {
            kind: if (is_comp) QuoteWatKind.QuoteComponent else QuoteWatKind.QuoteModule,
            span: span,
            wat: null,
            quote_chunks: ManagedVec<[]const u8>.init(std.heap.page_allocator),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.wat != null) _.wat.?.deinit(alloc);
        _.quote_chunks.deinit();
    }
}

/// A `(invoke [$mod] "name" args...)` WAST action.
pub struct WastInvoke {
    pub span: Span,
    pub module: Id?,
    pub name: []const u8,
    pub args: ManagedVec<WastArgCore>,

    pub static fn init(span: Span, module: Id?, name: []const u8): WastInvoke {
        return WastInvoke {
            span: span,
            module: module,
            name: name,
            args: ManagedVec<WastArgCore>.init(std.heap.page_allocator),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.args.deinit();
    }
}

/// Executable action inside `assert_return`, `assert_trap`, `assert_exhaustion`, `assert_exception`.
pub enum WastExecuteKind {
    Invoke,
    Get,
    Wat,
}

/// A WAST executable action (`invoke`, `get`, or inline `module`/`component`).
pub struct WastExecute {
    pub kind: WastExecuteKind,
    pub span: Span,
    pub invoke: WastInvoke?,
    pub get_module: Id?,
    pub get_global: []const u8,
    pub wat: Wat?,

    pub static fn fromInvoke(inv: WastInvoke): WastExecute {
        return WastExecute {
            kind: WastExecuteKind.Invoke,
            span: inv.span,
            invoke: inv,
            get_module: null,
            get_global: "",
            wat: null,
        };
    }

    pub static fn fromGet(span: Span, mod_id: Id?, global_name: []const u8): WastExecute {
        return WastExecute {
            kind: WastExecuteKind.Get,
            span: span,
            invoke: null,
            get_module: mod_id,
            get_global: global_name,
            wat: null,
        };
    }

    pub static fn fromWat(span: Span, w: Wat): WastExecute {
        return WastExecute {
            kind: WastExecuteKind.Wat,
            span: span,
            invoke: null,
            get_module: null,
            get_global: "",
            wat: w,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.invoke != null) _.invoke.?.deinit(alloc);
        if (_.wat != null) _.wat.?.deinit(alloc);
    }
}

/// Discriminant for a top-level WAST script directive.
pub enum WastDirectiveKind {
    Module,
    ModuleDefinition,
    ModuleInstance,
    Register,
    Invoke,
    AssertReturn,
    AssertTrap,
    AssertExhaustion,
    AssertMalformed,
    AssertInvalid,
    AssertUnlinkable,
    AssertException,
    Thread,
    Wait,
}

/// A single top-level directive in a `*.wast` spec test script.
pub struct WastDirective {
    pub kind: WastDirectiveKind,
    pub span: Span,
    pub quote_wat: QuoteWat?,
    pub instance_id: Id?,
    pub module_id: Id?,
    pub name: []const u8,
    pub message: []const u8,
    pub invoke: WastInvoke?,
    pub exec: WastExecute?,
    pub results: ManagedVec<WastRetCore>,

    pub static fn init(kind: WastDirectiveKind, span: Span): WastDirective {
        return WastDirective {
            kind: kind,
            span: span,
            quote_wat: null,
            instance_id: null,
            module_id: null,
            name: "",
            message: "",
            invoke: null,
            exec: null,
            results: ManagedVec<WastRetCore>.init(std.heap.page_allocator),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.quote_wat != null) _.quote_wat.?.deinit(alloc);
        if (_.invoke != null) _.invoke.?.deinit(alloc);
        if (_.exec != null) _.exec.?.deinit(alloc);
        _.results.deinit();
    }
}

/// A parsed `*.wast` script containing an ordered list of directives.
pub struct Wast {
    pub directives: ManagedVec<WastDirective>,

    pub static fn init(): Wast {
        return Wast {
            directives: ManagedVec<WastDirective>.init(std.heap.page_allocator),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.directives.items.len) {
            _.directives.items[i].deinit(alloc);
            i += 1;
        }
        _.directives.deinit();
    }

    pub fn len(): usize {
        return _.directives.items.len;
    }
}

// ============================================================================
// WAST Script Parsers
// ============================================================================

/// Parses a complete `*.wast` script (either a list of WAST directives or a single WAT module/component).
pub fn parseWast(p: *Parser): Wast! {
    const alloc = p.alloc();
    let wast = Wast.init();
    wast.directives.alloc = alloc;
    errdefer wast.deinit(alloc);

    if (isWastDirectiveAhead(p)) {
        while (!p.isEmpty()) {
            const d = try parseWastDirective(p);
            try wast.directives.push(d);
        }
    } else {
        const span = p.curSpan();
        const w = try parseWatDoc(p);
        let d = WastDirective.init(WastDirectiveKind.Module, span);
        d.quote_wat = QuoteWat.fromWat(span, w);
        try wast.directives.push(d);
    }

    return wast;
}

fn isWastDirectiveAhead(p: *Parser): bool {
    if (!p.peekLParen()) return false;
    if (kw := p.peek2AnyKeyword()) {
        if (std.mem.startsWith(u8, kw, "assert_")
            || std.mem.eql(u8, kw, "module")
            || std.mem.eql(u8, kw, "component")
            || std.mem.eql(u8, kw, "register")
            || std.mem.eql(u8, kw, "invoke")
            || std.mem.eql(u8, kw, "thread")
            || std.mem.eql(u8, kw, "wait"))
        {
            return true;
        }
    }
    return false;
}

pub fn parseWastDirective(p: *Parser): WastDirective! {
    const alloc = p.alloc();
    let sub = try p.enterParens();
    const span = sub.curSpan();
    const kw = try sub.parseAnyKeyword();

    if (std.mem.eql(u8, kw, "module")) {
        if (sub.tryParseKeyword("definition")) {
            let d = WastDirective.init(WastDirectiveKind.ModuleDefinition, span);
            d.quote_wat = try parseQuoteModuleBody(&sub, span);
            return d;
        }
        if (sub.tryParseKeyword("instance")) {
            let d = WastDirective.init(WastDirectiveKind.ModuleInstance, span);
            d.instance_id = try sub.tryParseId();
            d.module_id = try sub.tryParseId();
            try sub.expectEmpty();
            return d;
        }
        let d = WastDirective.init(WastDirectiveKind.Module, span);
        d.quote_wat = try parseQuoteModuleBody(&sub, span);
        return d;
    }

    if (std.mem.eql(u8, kw, "component")) {
        let d = WastDirective.init(WastDirectiveKind.Module, span);
        d.quote_wat = try parseQuoteComponentBody(&sub, span);
        return d;
    }

    if (std.mem.eql(u8, kw, "register")) {
        let d = WastDirective.init(WastDirectiveKind.Register, span);
        d.name = try sub.parseString();
        d.module_id = try sub.tryParseId();
        try sub.expectEmpty();
        return d;
    }

    if (std.mem.eql(u8, kw, "invoke")) {
        let d = WastDirective.init(WastDirectiveKind.Invoke, span);
        d.invoke = try parseWastInvokeBody(&sub, span);
        return d;
    }

    if (std.mem.eql(u8, kw, "assert_return")) {
        let d = WastDirective.init(WastDirectiveKind.AssertReturn, span);
        d.results.alloc = alloc;
        errdefer d.deinit(alloc);
        d.exec = try parseWastExecute(&sub);
        while (!sub.isEmpty()) {
            try d.results.push(try parseWastRetCore(&sub));
        }
        return d;
    }

    if (std.mem.eql(u8, kw, "assert_trap")) {
        let d = WastDirective.init(WastDirectiveKind.AssertTrap, span);
        errdefer d.deinit(alloc);
        d.exec = try parseWastExecute(&sub);
        d.message = try sub.parseString();
        try sub.expectEmpty();
        return d;
    }

    if (std.mem.eql(u8, kw, "assert_exhaustion")) {
        let d = WastDirective.init(WastDirectiveKind.AssertExhaustion, span);
        errdefer d.deinit(alloc);
        d.exec = try parseWastExecute(&sub);
        d.message = try sub.parseString();
        try sub.expectEmpty();
        return d;
    }

    if (std.mem.eql(u8, kw, "assert_exception")) {
        let d = WastDirective.init(WastDirectiveKind.AssertException, span);
        errdefer d.deinit(alloc);
        d.exec = try parseWastExecute(&sub);
        try sub.expectEmpty();
        return d;
    }

    if (std.mem.eql(u8, kw, "assert_malformed")) {
        let d = WastDirective.init(WastDirectiveKind.AssertMalformed, span);
        errdefer d.deinit(alloc);
        d.quote_wat = try parseQuoteWat(&sub);
        d.message = try sub.parseString();
        try sub.expectEmpty();
        return d;
    }

    if (std.mem.eql(u8, kw, "assert_invalid")) {
        let d = WastDirective.init(WastDirectiveKind.AssertInvalid, span);
        errdefer d.deinit(alloc);
        d.quote_wat = try parseQuoteWat(&sub);
        d.message = try sub.parseString();
        try sub.expectEmpty();
        return d;
    }

    if (std.mem.eql(u8, kw, "assert_unlinkable")) {
        let d = WastDirective.init(WastDirectiveKind.AssertUnlinkable, span);
        errdefer d.deinit(alloc);
        d.quote_wat = try parseQuoteWat(&sub);
        d.message = try sub.parseString();
        try sub.expectEmpty();
        return d;
    }

    if (std.mem.eql(u8, kw, "wait")) {
        let d = WastDirective.init(WastDirectiveKind.Wait, span);
        d.module_id = try sub.parseId();
        try sub.expectEmpty();
        return d;
    }

    if (std.mem.eql(u8, kw, "thread")) {
        let d = WastDirective.init(WastDirectiveKind.Thread, span);
        d.module_id = try sub.parseId();
        while (!sub.isEmpty()) {
            try sub.skipBalanced();
        }
        return d;
    }

    sub.fail("unknown WAST script directive");
    return error.UnexpectedToken;
}

fn parseQuoteWat(p: *Parser): QuoteWat! {
    let sub = try p.enterParens();
    const span = sub.curSpan();
    if (sub.tryParseKeyword("module")) {
        return try parseQuoteModuleBody(&sub, span);
    }
    if (sub.tryParseKeyword("component")) {
        return try parseQuoteComponentBody(&sub, span);
    }
    sub.fail("expected 'module' or 'component'");
    return error.UnexpectedToken;
}

fn parseQuoteModuleBody(p: *Parser, span: Span): QuoteWat! {
    const alloc = p.alloc();
    if (p.peekKeyword("quote")) {
        * = try p.parseKeyword("quote");
        let q = QuoteWat.initQuote(span, false);
        q.quote_chunks.alloc = alloc;
        errdefer q.deinit(alloc);
        while (!p.isEmpty()) {
            try q.quote_chunks.push(try p.parseStringBytes());
        }
        return q;
    }
    const m = try parseModuleAfterKeyword(p, span);
    return QuoteWat.fromWat(span, Wat.fromModule(m));
}

fn parseQuoteComponentBody(p: *Parser, span: Span): QuoteWat! {
    const alloc = p.alloc();
    if (p.peekKeyword("quote")) {
        * = try p.parseKeyword("quote");
        let q = QuoteWat.initQuote(span, true);
        q.quote_chunks.alloc = alloc;
        errdefer q.deinit(alloc);
        while (!p.isEmpty()) {
            try q.quote_chunks.push(try p.parseStringBytes());
        }
        return q;
    }
    const c = try parseComponentAfterKeyword(p, span);
    return QuoteWat.fromWat(span, Wat.fromComponent(c));
}

fn parseWastInvokeBody(p: *Parser, span: Span): WastInvoke! {
    const alloc = p.alloc();
    const mod_id = try p.tryParseId();
    const name = try p.parseString();
    let inv = WastInvoke.init(span, mod_id, name);
    inv.args.alloc = alloc;
    errdefer inv.deinit(alloc);
    while (!p.isEmpty()) {
        try inv.args.push(try parseWastArgCore(p));
    }
    return inv;
}

fn parseWastExecute(p: *Parser): WastExecute! {
    let sub = try p.enterParens();
    const span = sub.curSpan();
    if (sub.tryParseKeyword("invoke")) {
        return WastExecute.fromInvoke(try parseWastInvokeBody(&sub, span));
    }
    if (sub.tryParseKeyword("get")) {
        const mod_id = try sub.tryParseId();
        const gname = try sub.parseString();
        try sub.expectEmpty();
        return WastExecute.fromGet(span, mod_id, gname);
    }
    if (sub.tryParseKeyword("module")) {
        const m = try parseModuleAfterKeyword(&sub, span);
        return WastExecute.fromWat(span, Wat.fromModule(m));
    }
    if (sub.tryParseKeyword("component")) {
        const c = try parseComponentAfterKeyword(&sub, span);
        return WastExecute.fromWat(span, Wat.fromComponent(c));
    }
    sub.fail("expected 'invoke', 'get', 'module', or 'component' in WAST execute");
    return error.UnexpectedToken;
}

pub fn parseWastArgCore(p: *Parser): WastArgCore! {
    let sub = try p.enterParens();
    const kw = try sub.parseAnyKeyword();
    if (std.mem.eql(u8, kw, "i32.const")) {
        const v = try sub.parseI32();
        try sub.expectEmpty();
        return WastArgCore.i32Val(v);
    }
    if (std.mem.eql(u8, kw, "i64.const")) {
        const v = try sub.parseI64();
        try sub.expectEmpty();
        return WastArgCore.i64Val(v);
    }
    if (std.mem.eql(u8, kw, "f32.const")) {
        const v = try sub.parseF32();
        try sub.expectEmpty();
        return WastArgCore.f32Val(v);
    }
    if (std.mem.eql(u8, kw, "f64.const")) {
        const v = try sub.parseF64();
        try sub.expectEmpty();
        return WastArgCore.f64Val(v);
    }
    if (std.mem.eql(u8, kw, "v128.const")) {
        const v = try parseV128Const(&sub);
        try sub.expectEmpty();
        return WastArgCore.v128Val(v);
    }
    if (std.mem.eql(u8, kw, "ref.null")) {
        let a = WastArgCore.i32Val(0);
        a.kind = WastArgCoreKind.RefNull;
        a.heap_type = try parseHeapType(&sub);
        try sub.expectEmpty();
        return a;
    }
    if (std.mem.eql(u8, kw, "ref.extern")) {
        let a = WastArgCore.i32Val(0);
        a.kind = WastArgCoreKind.RefExtern;
        a.host_id = try sub.parseU32();
        try sub.expectEmpty();
        return a;
    }
    sub.fail("unknown WAST argument expression");
    return error.UnexpectedToken;
}

pub fn parseWastRetCore(p: *Parser): WastRetCore! {
    let sub = try p.enterParens();
    const kw = try sub.parseAnyKeyword();
    if (std.mem.eql(u8, kw, "i32.const")) {
        const v = try sub.parseI32();
        try sub.expectEmpty();
        return WastRetCore.i32Val(v);
    }
    if (std.mem.eql(u8, kw, "i64.const")) {
        const v = try sub.parseI64();
        try sub.expectEmpty();
        return WastRetCore.i64Val(v);
    }
    if (std.mem.eql(u8, kw, "f32.const")) {
        if (sub.tryParseKeyword("nan:canonical")) {
            try sub.expectEmpty();
            return WastRetCore.f32Pat(NanPatternF32.canonical());
        }
        if (sub.tryParseKeyword("nan:arithmetic")) {
            try sub.expectEmpty();
            return WastRetCore.f32Pat(NanPatternF32.arithmetic());
        }
        const v = try sub.parseF32();
        try sub.expectEmpty();
        return WastRetCore.f32Pat(NanPatternF32.value(v));
    }
    if (std.mem.eql(u8, kw, "f64.const")) {
        if (sub.tryParseKeyword("nan:canonical")) {
            try sub.expectEmpty();
            return WastRetCore.f64Pat(NanPatternF64.canonical());
        }
        if (sub.tryParseKeyword("nan:arithmetic")) {
            try sub.expectEmpty();
            return WastRetCore.f64Pat(NanPatternF64.arithmetic());
        }
        const v = try sub.parseF64();
        try sub.expectEmpty();
        return WastRetCore.f64Pat(NanPatternF64.value(v));
    }
    if (std.mem.eql(u8, kw, "v128.const")) {
        const v = try parseV128Const(&sub);
        try sub.expectEmpty();
        return WastRetCore.v128Val(v);
    }
    if (std.mem.eql(u8, kw, "ref.null")) {
        let r = WastRetCore.i32Val(0);
        r.kind = WastRetCoreKind.RefNull;
        if (!sub.isEmpty()) r.heap_type = try parseHeapType(&sub);
        try sub.expectEmpty();
        return r;
    }
    if (std.mem.eql(u8, kw, "ref.func")) {
        let r = WastRetCore.i32Val(0);
        r.kind = WastRetCoreKind.RefFunc;
        try sub.expectEmpty();
        return r;
    }
    if (std.mem.eql(u8, kw, "ref.extern")) {
        let r = WastRetCore.i32Val(0);
        r.kind = WastRetCoreKind.RefExtern;
        if (!sub.isEmpty()) r.host_id = try sub.parseU32();
        try sub.expectEmpty();
        return r;
    }
    if (std.mem.eql(u8, kw, "ref.any")) {
        let r = WastRetCore.i32Val(0);
        r.kind = WastRetCoreKind.RefAny;
        try sub.expectEmpty();
        return r;
    }
    if (std.mem.eql(u8, kw, "ref.eq")) {
        let r = WastRetCore.i32Val(0);
        r.kind = WastRetCoreKind.RefEq;
        try sub.expectEmpty();
        return r;
    }
    if (std.mem.eql(u8, kw, "ref.i31")) {
        let r = WastRetCore.i32Val(0);
        r.kind = WastRetCoreKind.RefI31;
        try sub.expectEmpty();
        return r;
    }
    if (std.mem.eql(u8, kw, "ref.struct")) {
        let r = WastRetCore.i32Val(0);
        r.kind = WastRetCoreKind.RefStruct;
        try sub.expectEmpty();
        return r;
    }
    if (std.mem.eql(u8, kw, "ref.array")) {
        let r = WastRetCore.i32Val(0);
        r.kind = WastRetCoreKind.RefArray;
        try sub.expectEmpty();
        return r;
    }
    if (std.mem.eql(u8, kw, "ref.exn")) {
        let r = WastRetCore.i32Val(0);
        r.kind = WastRetCoreKind.RefExn;
        try sub.expectEmpty();
        return r;
    }
    sub.fail("unknown WAST expected return expression");
    return error.UnexpectedToken;
}
