// Core WebAssembly Import, InlineImport, Export, InlineExport, and ItemSig AST & parsers.
// Ported from crates.io/wast@264.0.0 src/core/import.rs and src/core/export.rs.

import { Span } from "../error.cp";
import { Id, Index, NameAnnotation } from "../token.cp";
import { Parser } from "../parser.cp";
import {
    TypeUse,
    TableType,
    MemoryType,
    GlobalType,
    TagType,
    RefType,
    ValType,
    Limits,
    parseTypeUse,
    parseTableType,
    parseMemoryType,
    parseGlobalType,
} from "./types.cp";

const std = @import("std");
import { ManagedVec } from "cap:col";

/// External item kind discriminant for imports and exports.
pub enum ExportKind {
    Func,
    Table,
    Memory,
    Global,
    Tag,
}

/// Returns the WebAssembly binary external kind byte for `ExportKind`.
pub fn exportKindByte(kind: ExportKind): u8 {
    return switch (kind) {
        ExportKind.Func => 0x00,
        ExportKind.Table => 0x01,
        ExportKind.Memory => 0x02,
        ExportKind.Global => 0x03,
        ExportKind.Tag => 0x04,
    };
}

/// Parses an external kind keyword (`func`, `table`, `memory`, `global`, `tag`).
pub fn parseExportKind(p: *Parser): ExportKind! {
    if (p.tryParseKeyword("func")) return ExportKind.Func;
    if (p.tryParseKeyword("table")) return ExportKind.Table;
    if (p.tryParseKeyword("memory")) return ExportKind.Memory;
    if (p.tryParseKeyword("global")) return ExportKind.Global;
    if (p.tryParseKeyword("tag")) return ExportKind.Tag;
    p.fail("expected 'func', 'table', 'memory', 'global', or 'tag'");
    return error.UnexpectedToken;
}

/// An inline `(export "name")` attached to a func, table, memory, global, or tag.
pub struct InlineExport {
    pub names: ManagedVec<[]const u8>,

    pub static fn init(): InlineExport {
        return InlineExport {
            names: ManagedVec<[]const u8>.init(std.heap.page_allocator),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.names.deinit();
    }

    pub fn len(): usize {
        return _.names.items.len;
    }
}

/// Parses zero or more `(export "name")` inline export clauses.
pub fn parseInlineExports(p: *Parser): InlineExport! {
    const alloc = p.alloc();
    let exps = InlineExport.init();
    exps.names.alloc = alloc;
    errdefer exps.deinit(alloc);

    while (p.peek2Keyword("export")) {
        let sub = try p.enterParens();
        * = try sub.parseKeyword("export");
        const name = try sub.parseString();
        try sub.expectEmpty();
        try exps.names.push(name);
    }
    return exps;
}

/// A standalone `(export "name" (func|table|memory|global|tag $idx))` module field.
pub struct Export {
    pub span: Span,
    pub name: []const u8,
    pub kind: ExportKind,
    pub item: Index,

    pub static fn init(span: Span, name: []const u8, kind: ExportKind, item: Index): Export {
        return Export {
            span: span,
            name: name,
            kind: kind,
            item: item,
        };
    }
}

/// Parses an `(export ...)` module field body (after `export` keyword).
pub fn parseExportBody(p: *Parser, span: Span): Export! {
    const name = try p.parseString();
    let sub = try p.enterParens();
    const kind = try parseExportKind(&sub);
    const idx = try sub.parseIndex();
    try sub.expectEmpty();
    try p.expectEmpty();
    return Export.init(span, name, kind, idx);
}

/// An inline `(import "mod" "field")` clause on a func, table, memory, global, or tag.
pub struct InlineImport {
    pub module: []const u8,
    pub field: []const u8,

    pub static fn init(module: []const u8, field: []const u8): InlineImport {
        return InlineImport {
            module: module,
            field: field,
        };
    }
}

/// Parses an optional `(import "mod" "field")` inline import clause.
pub fn tryParseInlineImport(p: *Parser): InlineImport?! {
    if (!p.peek2Keyword("import")) return null;
    let sub = try p.enterParens();
    * = try sub.parseKeyword("import");
    const mod_name = try sub.parseString();
    const field_name = try sub.parseString();
    try sub.expectEmpty();
    return InlineImport.init(mod_name, field_name);
}

/// Descriptor payload for a Core WebAssembly `Import`.
pub struct ItemSig {
    pub span: Span,
    pub id: Id?,
    pub name: NameAnnotation?,
    pub kind: ExportKind,
    pub func_ty: TypeUse,
    pub table_ty: TableType,
    pub memory_ty: MemoryType,
    pub global_ty: GlobalType,
    pub tag_ty: TagType,

    pub static fn initFunc(span: Span, id: Id?, name: NameAnnotation?, ty: TypeUse): ItemSig {
        return ItemSig {
            span: span,
            id: id,
            name: name,
            kind: ExportKind.Func,
            func_ty: ty,
            table_ty: TableType { limits: Limits.init(0, null), elem: RefType.funcref() },
            memory_ty: MemoryType { limits: Limits.init(0, null) },
            global_ty: GlobalType { ty: ValType.tI32(), mutable: false, shared: false },
            tag_ty: TagType { ty: TypeUse.empty() },
        };
    }

    pub static fn initTable(span: Span, id: Id?, name: NameAnnotation?, ty: TableType): ItemSig {
        return ItemSig {
            span: span,
            id: id,
            name: name,
            kind: ExportKind.Table,
            func_ty: TypeUse.empty(),
            table_ty: ty,
            memory_ty: MemoryType { limits: Limits.init(0, null) },
            global_ty: GlobalType { ty: ValType.tI32(), mutable: false, shared: false },
            tag_ty: TagType { ty: TypeUse.empty() },
        };
    }

    pub static fn initMemory(span: Span, id: Id?, name: NameAnnotation?, ty: MemoryType): ItemSig {
        return ItemSig {
            span: span,
            id: id,
            name: name,
            kind: ExportKind.Memory,
            func_ty: TypeUse.empty(),
            table_ty: TableType { limits: Limits.init(0, null), elem: RefType.funcref() },
            memory_ty: ty,
            global_ty: GlobalType { ty: ValType.tI32(), mutable: false, shared: false },
            tag_ty: TagType { ty: TypeUse.empty() },
        };
    }

    pub static fn initGlobal(span: Span, id: Id?, name: NameAnnotation?, ty: GlobalType): ItemSig {
        return ItemSig {
            span: span,
            id: id,
            name: name,
            kind: ExportKind.Global,
            func_ty: TypeUse.empty(),
            table_ty: TableType { limits: Limits.init(0, null), elem: RefType.funcref() },
            memory_ty: MemoryType { limits: Limits.init(0, null) },
            global_ty: ty,
            tag_ty: TagType { ty: TypeUse.empty() },
        };
    }

    pub static fn initTag(span: Span, id: Id?, name: NameAnnotation?, ty: TagType): ItemSig {
        return ItemSig {
            span: span,
            id: id,
            name: name,
            kind: ExportKind.Tag,
            func_ty: TypeUse.empty(),
            table_ty: TableType { limits: Limits.init(0, null), elem: RefType.funcref() },
            memory_ty: MemoryType { limits: Limits.init(0, null) },
            global_ty: GlobalType { ty: ValType.tI32(), mutable: false, shared: false },
            tag_ty: ty,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.func_ty.deinit(alloc);
        _.tag_ty.deinit(alloc);
    }
}

/// Parses an import item descriptor `(func|table|memory|global|tag [$id] ...)`.
pub fn parseItemSig(p: *Parser): ItemSig! {
    let sub = try p.enterParens();
    const span = sub.curSpan();
    const kind = try parseExportKind(&sub);
    const id = try sub.tryParseId();
    const name = try sub.tryParseNameAnnotation();
    switch (kind) {
        ExportKind.Func => {
            const ty = try parseTypeUse(&sub);
            try sub.expectEmpty();
            return ItemSig.initFunc(span, id, name, ty);
        },
        ExportKind.Table => {
            const ty = try parseTableType(&sub);
            try sub.expectEmpty();
            return ItemSig.initTable(span, id, name, ty);
        },
        ExportKind.Memory => {
            const ty = try parseMemoryType(&sub);
            try sub.expectEmpty();
            return ItemSig.initMemory(span, id, name, ty);
        },
        ExportKind.Global => {
            const ty = try parseGlobalType(&sub);
            try sub.expectEmpty();
            return ItemSig.initGlobal(span, id, name, ty);
        },
        ExportKind.Tag => {
            const ty = try parseTypeUse(&sub);
            try sub.expectEmpty();
            return ItemSig.initTag(span, id, name, TagType { ty: ty });
        },
    }
}

/// A Core WebAssembly `(import "mod" "field" (func|table|memory|global|tag ...))` module field.
pub struct Import {
    pub span: Span,
    pub module: []const u8,
    pub field: []const u8,
    pub item: ItemSig,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.item.deinit(alloc);
    }
}

/// Parses an `(import ...)` module field body (after `import` keyword).
pub fn parseImportBody(p: *Parser, span: Span): Import! {
    const module_name = try p.parseString();
    const field_name = try p.parseString();
    const item = try parseItemSig(p);
    try p.expectEmpty();
    return Import {
        span: span,
        module: module_name,
        field: field_name,
        item: item,
    };
}
