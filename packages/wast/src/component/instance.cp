// WebAssembly Component Model Core/Component Instances, Aliases, and Nested Modules AST & parsers.
// Ported from crates.io/wast@264.0.0 src/component/{instance,alias,module}.rs.

import { Span } from "../error.cp";
import { Id, Index } from "../token.cp";
import { Parser } from "../parser.cp";
import { ExportKind, parseExportKind } from "../core/import_export.cp";
import { ManagedVec } from "cap:col";

const std = @import("std");

/// External sort discriminant for Component Model items (both core and component-level).
pub enum ComponentSort {
    CoreFunc,
    CoreTable,
    CoreMemory,
    CoreGlobal,
    CoreType,
    CoreModule,
    CoreInstance,
    Func,
    Value,
    Type,
    Component,
    Instance,
}

/// Parses a Component Model sort (`(core func|table|memory|global|type|module|instance)` or `func|value|type|component|instance`).
pub fn parseComponentSort(p: *Parser): ComponentSort! {
    if (p.tryParseKeyword("core")) {
        if (p.tryParseKeyword("func")) return ComponentSort.CoreFunc;
        if (p.tryParseKeyword("table")) return ComponentSort.CoreTable;
        if (p.tryParseKeyword("memory")) return ComponentSort.CoreMemory;
        if (p.tryParseKeyword("global")) return ComponentSort.CoreGlobal;
        if (p.tryParseKeyword("type")) return ComponentSort.CoreType;
        if (p.tryParseKeyword("module")) return ComponentSort.CoreModule;
        if (p.tryParseKeyword("instance")) return ComponentSort.CoreInstance;
        p.fail("expected core sort after 'core'");
        return error.UnexpectedToken;
    }
    if (p.tryParseKeyword("func")) return ComponentSort.Func;
    if (p.tryParseKeyword("value")) return ComponentSort.Value;
    if (p.tryParseKeyword("type")) return ComponentSort.Type;
    if (p.tryParseKeyword("component")) return ComponentSort.Component;
    if (p.tryParseKeyword("instance")) return ComponentSort.Instance;
    p.fail("expected component sort");
    return error.UnexpectedToken;
}

/// An inline `(with "name" (instance $i))` argument for `(core instance (instantiate ...))`.
pub struct CoreInstanceArg {
    pub name: []const u8,
    pub instance_idx: Index,
}

/// An inline `(export "name" (func|table|memory|global $idx))` for synthetic `(core instance ...)`.
pub struct CoreInstanceExport {
    pub name: []const u8,
    pub kind: ExportKind,
    pub item: Index,
}

/// Whether a `CoreInstance` instantiates a module or constructs a synthetic bag of exports.
pub enum CoreInstanceKind {
    Instantiate,
    FromExports,
}

/// A Component Model `(core instance $id ...)` field.
pub struct CoreInstance {
    pub span: Span,
    pub id: Id?,
    pub kind: CoreInstanceKind,
    pub module_idx: Index,
    pub args: ManagedVec<CoreInstanceArg>,
    pub exports: ManagedVec<CoreInstanceExport>,

    pub static fn init(span: Span, id: Id?, kind: CoreInstanceKind): CoreInstance {
        return CoreInstance {
            span: span,
            id: id,
            kind: kind,
            module_idx: Index.fromNum(0, span),
            args: ManagedVec<CoreInstanceArg>.init(std.heap.page_allocator),
            exports: ManagedVec<CoreInstanceExport>.init(std.heap.page_allocator),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.args.deinit();
        _.exports.deinit();
    }
}

/// Parses a `(core instance [$id] ...)` body (after `core` and `instance` keywords).
pub fn parseCoreInstanceBody(p: *Parser, span: Span): CoreInstance! {
    const alloc = p.alloc();
    const id = try p.tryParseId();

    if (p.peek2Keyword("instantiate")) {
        let isub = try p.enterParens();
        * = try isub.parseKeyword("instantiate");
        let inst = CoreInstance.init(span, id, CoreInstanceKind.Instantiate);
        inst.args.alloc = alloc;
        errdefer inst.deinit(alloc);
        inst.module_idx = try isub.parseIndex();
        while (!isub.isEmpty()) {
            let wsub = try isub.enterParens();
            * = try wsub.parseKeyword("with");
            const arg_name = try wsub.parseString();
            let asub = try wsub.enterParens();
            * = try asub.parseKeyword("instance");
            const idx = try asub.parseIndex();
            try asub.expectEmpty();
            try wsub.expectEmpty();
            try inst.args.push(CoreInstanceArg { name: arg_name, instance_idx: idx });
        }
        try p.expectEmpty();
        return inst;
    }

    let inst = CoreInstance.init(span, id, CoreInstanceKind.FromExports);
    inst.exports.alloc = alloc;
    errdefer inst.deinit(alloc);
    while (!p.isEmpty()) {
        let esub = try p.enterParens();
        * = try esub.parseKeyword("export");
        const ename = try esub.parseString();
        let ksub = try esub.enterParens();
        const kind = try parseExportKind(&ksub);
        const idx = try ksub.parseIndex();
        try ksub.expectEmpty();
        try esub.expectEmpty();
        try inst.exports.push(CoreInstanceExport { name: ename, kind: kind, item: idx });
    }
    return inst;
}

/// An argument to `(instance (instantiate $comp (with "name" (sort $idx))...))`.
pub struct ComponentInstanceArg {
    pub name: []const u8,
    pub sort: ComponentSort,
    pub index: Index,
}

/// Whether a `ComponentInstance` instantiates a component or builds from exports.
pub enum ComponentInstanceKind {
    Instantiate,
    FromExports,
}

/// A Component Model `(instance $id ...)` field.
pub struct ComponentInstance {
    pub span: Span,
    pub id: Id?,
    pub kind: ComponentInstanceKind,
    pub component_idx: Index,
    pub args: ManagedVec<ComponentInstanceArg>,

    pub static fn init(span: Span, id: Id?, kind: ComponentInstanceKind): ComponentInstance {
        return ComponentInstance {
            span: span,
            id: id,
            kind: kind,
            component_idx: Index.fromNum(0, span),
            args: ManagedVec<ComponentInstanceArg>.init(std.heap.page_allocator),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.args.deinit();
    }
}

/// Parses a Component Model `(instance [$id] ...)` body (after `instance` keyword).
pub fn parseComponentInstanceBody(p: *Parser, span: Span): ComponentInstance! {
    const alloc = p.alloc();
    const id = try p.tryParseId();

    if (p.peek2Keyword("instantiate")) {
        let isub = try p.enterParens();
        * = try isub.parseKeyword("instantiate");
        let inst = ComponentInstance.init(span, id, ComponentInstanceKind.Instantiate);
        inst.args.alloc = alloc;
        errdefer inst.deinit(alloc);
        inst.component_idx = try isub.parseIndex();
        while (!isub.isEmpty()) {
            let wsub = try isub.enterParens();
            * = try wsub.parseKeyword("with");
            const arg_name = try wsub.parseString();
            let asub = try wsub.enterParens();
            const sort = try parseComponentSort(&asub);
            const idx = try asub.parseIndex();
            try asub.expectEmpty();
            try wsub.expectEmpty();
            try inst.args.push(ComponentInstanceArg { name: arg_name, sort: sort, index: idx });
        }
        try p.expectEmpty();
        return inst;
    }

    let inst = ComponentInstance.init(span, id, ComponentInstanceKind.FromExports);
    inst.args.alloc = alloc;
    errdefer inst.deinit(alloc);
    while (!p.isEmpty()) {
        let esub = try p.enterParens();
        * = try esub.parseKeyword("export");
        const ename = try esub.parseString();
        let ksub = try esub.enterParens();
        const sort = try parseComponentSort(&ksub);
        const idx = try ksub.parseIndex();
        try ksub.expectEmpty();
        try esub.expectEmpty();
        try inst.args.push(ComponentInstanceArg { name: ename, sort: sort, index: idx });
    }
    return inst;
}

/// Target of a Component Model `(alias ...)` declaration.
pub enum AliasTargetKind {
    Export,
    CoreExport,
    Outer,
}

/// A Component Model `(alias ...)` field.
pub struct Alias {
    pub span: Span,
    pub id: Id?,
    pub target_kind: AliasTargetKind,
    pub instance_idx: Index,
    pub export_name: []const u8,
    pub outer_count: u32,
    pub outer_idx: Index,
    pub sort: ComponentSort,

    pub static fn init(span: Span): Alias {
        return Alias {
            span: span,
            id: null,
            target_kind: AliasTargetKind.Export,
            instance_idx: Index.fromNum(0, span),
            export_name: "",
            outer_count: 0,
            outer_idx: Index.fromNum(0, span),
            sort: ComponentSort.Func,
        };
    }
}

/// Parses a Component Model `(alias ...)` body (after `alias` keyword).
pub fn parseAliasBody(p: *Parser, span: Span): Alias! {
    let al = Alias.init(span);

    if (p.tryParseKeyword("export")) {
        al.target_kind = AliasTargetKind.Export;
        al.instance_idx = try p.parseIndex();
        al.export_name = try p.parseString();
    } else if (p.tryParseKeyword("core")) {
        * = try p.parseKeyword("export");
        al.target_kind = AliasTargetKind.CoreExport;
        al.instance_idx = try p.parseIndex();
        al.export_name = try p.parseString();
    } else if (p.tryParseKeyword("outer")) {
        al.target_kind = AliasTargetKind.Outer;
        al.outer_count = try p.parseU32();
        al.outer_idx = try p.parseIndex();
    } else {
        p.fail("expected 'export', 'core export', or 'outer' in alias");
        return error.UnexpectedToken;
    }

    // Trailing `(func|core func|type|... [$id])`
    let ssub = try p.enterParens();
    al.sort = try parseComponentSort(&ssub);
    al.id = try ssub.tryParseId();
    try ssub.expectEmpty();
    try p.expectEmpty();
    return al;
}
