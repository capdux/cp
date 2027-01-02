// WebAssembly Component Model Imports, Exports, and Start Function AST & parsers.
// Ported from crates.io/wast@264.0.0 src/component/{import,export,item_ref}.rs.

import { Span } from "../error.cp";
import { Id, Index } from "../token.cp";
import { Parser } from "../parser.cp";
import {
    ComponentTypeUse,
    ComponentValType,
    TypeBounds,
    parseComponentTypeUse,
    parseComponentValType,
    parseTypeBounds,
} from "./types.cp";
import { ComponentSort, parseComponentSort } from "./instance.cp";
import { ManagedVec } from "cap:col";

const std = @import("std");

/// Descriptor kind for a Component Model `import` or `export` type annotation.
pub enum ComponentExternDescKind {
    CoreModule,
    Func,
    Value,
    Type,
    Component,
    Instance,
}

/// Descriptor for a Component Model import item `(func|type|instance|component|core module|value [$id] ...)`.
pub struct ComponentExternDesc {
    pub kind: ComponentExternDescKind,
    pub id: Id?,
    pub type_idx: Index?,
    pub func_ty: ComponentTypeUse,
    pub val_ty: ComponentValType?,
    pub type_bounds: TypeBounds?,

    pub static fn init(kind: ComponentExternDescKind, id: Id?): ComponentExternDesc {
        return ComponentExternDesc {
            kind: kind,
            id: id,
            type_idx: null,
            func_ty: ComponentTypeUse.empty(),
            val_ty: null,
            type_bounds: null,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.func_ty.deinit(alloc);
    }
}

/// Parses a Component Model external descriptor `(...)`.
pub fn parseComponentExternDesc(p: *Parser): ComponentExternDesc! {
    let sub = try p.enterParens();

    if (sub.tryParseKeyword("core")) {
        * = try sub.parseKeyword("module");
        const id = try sub.tryParseId();
        let tidx: Index? = null;
        if (sub.peek2Keyword("type")) {
            let tsub = try sub.enterParens();
            * = try tsub.parseKeyword("type");
            tidx = try tsub.parseIndex();
            try tsub.expectEmpty();
        }
        try sub.expectEmpty();
        let d = ComponentExternDesc.init(ComponentExternDescKind.CoreModule, id);
        d.type_idx = tidx;
        return d;
    }

    if (sub.tryParseKeyword("func")) {
        const id = try sub.tryParseId();
        const tu = try parseComponentTypeUse(&sub);
        try sub.expectEmpty();
        let d = ComponentExternDesc.init(ComponentExternDescKind.Func, id);
        d.func_ty = tu;
        return d;
    }

    if (sub.tryParseKeyword("value")) {
        const id = try sub.tryParseId();
        const vt = try parseComponentValType(&sub);
        try sub.expectEmpty();
        let d = ComponentExternDesc.init(ComponentExternDescKind.Value, id);
        d.val_ty = vt;
        return d;
    }

    if (sub.tryParseKeyword("type")) {
        const id = try sub.tryParseId();
        const bounds = try parseTypeBounds(&sub);
        try sub.expectEmpty();
        let d = ComponentExternDesc.init(ComponentExternDescKind.Type, id);
        d.type_bounds = bounds;
        return d;
    }

    if (sub.tryParseKeyword("component")) {
        const id = try sub.tryParseId();
        let tidx: Index? = null;
        if (sub.peek2Keyword("type")) {
            let tsub = try sub.enterParens();
            * = try tsub.parseKeyword("type");
            tidx = try tsub.parseIndex();
            try tsub.expectEmpty();
        }
        try sub.expectEmpty();
        let d = ComponentExternDesc.init(ComponentExternDescKind.Component, id);
        d.type_idx = tidx;
        return d;
    }

    if (sub.tryParseKeyword("instance")) {
        const id = try sub.tryParseId();
        let tidx: Index? = null;
        if (sub.peek2Keyword("type")) {
            let tsub = try sub.enterParens();
            * = try tsub.parseKeyword("type");
            tidx = try tsub.parseIndex();
            try tsub.expectEmpty();
        }
        try sub.expectEmpty();
        let d = ComponentExternDesc.init(ComponentExternDescKind.Instance, id);
        d.type_idx = tidx;
        return d;
    }

    sub.fail("expected component extern descriptor (func, type, instance, component, core module, value)");
    return error.UnexpectedToken;
}

/// A Component Model `(import "name" (desc ...))` field.
pub struct ComponentImport {
    pub span: Span,
    pub name: []const u8,
    pub desc: ComponentExternDesc,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.desc.deinit(alloc);
    }
}

/// Parses a Component Model `(import "name" ...)` body (after `import` keyword).
pub fn parseComponentImportBody(p: *Parser, span: Span): ComponentImport! {
    const name = try p.parseString();
    const desc = try parseComponentExternDesc(p);
    try p.expectEmpty();
    return ComponentImport {
        span: span,
        name: name,
        desc: desc,
    };
}

/// A Component Model `(export [$id] "name" (sort $idx) [(type ...)])` field.
pub struct ComponentExport {
    pub span: Span,
    pub id: Id?,
    pub name: []const u8,
    pub sort: ComponentSort,
    pub index: Index,
    pub ty: ComponentExternDesc?,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.ty != null) _.ty.?.deinit(alloc);
    }
}

/// Parses a Component Model `(export ...)` body (after `export` keyword).
pub fn parseComponentExportBody(p: *Parser, span: Span): ComponentExport! {
    const id = try p.tryParseId();
    const name = try p.parseString();
    let ssub = try p.enterParens();
    const sort = try parseComponentSort(&ssub);
    const idx = try ssub.parseIndex();
    try ssub.expectEmpty();

    let ty: ComponentExternDesc? = null;
    if (!p.isEmpty()) {
        ty = try parseComponentExternDesc(p);
    }
    try p.expectEmpty();
    return ComponentExport {
        span: span,
        id: id,
        name: name,
        sort: sort,
        index: idx,
        ty: ty,
    };
}

/// A Component Model `(start $func (value $v)* (result ...)*)` field.
pub struct ComponentStartFunction {
    pub span: Span,
    pub func: Index,
    pub args: ManagedVec<Index>,
    pub results: u32,

    pub static fn init(span: Span, func: Index): ComponentStartFunction {
        return ComponentStartFunction {
            span: span,
            func: func,
            args: ManagedVec<Index>.init(std.heap.page_allocator),
            results: 0,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.args.deinit();
    }
}

/// Parses a Component Model `(start ...)` body (after `start` keyword).
pub fn parseComponentStartBody(p: *Parser, span: Span): ComponentStartFunction! {
    const alloc = p.alloc();
    const func_idx = try p.parseIndex();
    let st = ComponentStartFunction.init(span, func_idx);
    st.args.alloc = alloc;
    errdefer st.deinit(alloc);

    while (p.peek2Keyword("value")) {
        let vsub = try p.enterParens();
        * = try vsub.parseKeyword("value");
        try st.args.push(try vsub.parseIndex());
        try vsub.expectEmpty();
    }
    while (p.peek2Keyword("result")) {
        let rsub = try p.enterParens();
        * = try rsub.parseKeyword("result");
        while (!rsub.isEmpty()) {
            try rsub.skipBalanced();
            st.results += 1;
        }
    }
    try p.expectEmpty();
    return st;
}
