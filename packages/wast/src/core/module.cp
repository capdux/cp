// Core WebAssembly Module & ModuleField AST and top-level parser.
// Ported from crates.io/wast@264.0.0 src/core/module.rs.

import { Span } from "../error.cp";
import { Id, Index, NameAnnotation } from "../token.cp";
import { Parser } from "../parser.cp";
import { ANN_CUSTOM, ANN_PRODUCERS, ANN_DYLINK_0 } from "../annotation.cp";
import {
    TypeDef,
    RecGroup,
    SubType,
    CompositeType,
    FuncType,
    TableType,
    MemoryType,
    GlobalType,
    TagType,
    TypeUse,
    Limits,
    RefType,
    ValType,
    parseTypeDefBody,
    parseRecGroupBody,
} from "./types.cp";
import {
    Import,
    Export,
    ExportKind,
    ItemSig,
    InlineExport,
    parseImportBody,
    parseExportBody,
} from "./import_export.cp";
import { Func, FuncKind, Start, Tag, TagKind, parseFuncBody, parseStartBody, parseTagBody } from "./func.cp";
import { Table, TableKind, Elem, ElemKind, ElemPayload, parseTableBody, parseElemBody } from "./table.cp";
import { Memory, MemoryKind, Data, DataKind, parseMemoryBody, parseDataBody } from "./memory.cp";
import { Global, GlobalKind, parseGlobalBody } from "./global.cp";
import {
    Custom,
    RawCustomSection,
    parseCustomAnnotationBody,
    parseProducersAnnotationBody,
    parseDylink0AnnotationBody,
} from "./custom.cp";
import { Expression } from "./expr.cp";
import { ManagedVec } from "cap:col";

const std = @import("std");

/// Discriminant for a `ModuleField` inside a Core WebAssembly module.
pub enum ModuleFieldKind {
    Type,
    Rec,
    Import,
    Func,
    Table,
    Memory,
    Global,
    Export,
    Start,
    Elem,
    Data,
    Tag,
    Custom,
}

/// A single field inside a Core WebAssembly `(module ...)` AST.
pub struct ModuleField {
    pub kind: ModuleFieldKind,
    pub type_def: TypeDef?,
    pub rec_group: RecGroup?,
    pub import_item: Import?,
    pub func: Func?,
    pub table: Table?,
    pub memory: Memory?,
    pub global: Global?,
    pub export_item: Export?,
    pub start: Start?,
    pub elem: Elem?,
    pub data: Data?,
    pub tag: Tag?,
    pub custom: Custom?,

    pub static fn empty(kind: ModuleFieldKind): ModuleField {
        return ModuleField {
            kind: kind,
            type_def: null,
            rec_group: null,
            import_item: null,
            func: null,
            table: null,
            memory: null,
            global: null,
            export_item: null,
            start: null,
            elem: null,
            data: null,
            tag: null,
            custom: null,
        };
    }

    pub static fn fromType(td: TypeDef): ModuleField {
        let f = ModuleField.empty(ModuleFieldKind.Type);
        f.type_def = td;
        return f;
    }

    pub static fn fromRec(rec: RecGroup): ModuleField {
        let f = ModuleField.empty(ModuleFieldKind.Rec);
        f.rec_group = rec;
        return f;
    }

    pub static fn fromImport(imp: Import): ModuleField {
        let f = ModuleField.empty(ModuleFieldKind.Import);
        f.import_item = imp;
        return f;
    }

    pub static fn fromFunc(func: Func): ModuleField {
        let f = ModuleField.empty(ModuleFieldKind.Func);
        f.func = func;
        return f;
    }

    pub static fn fromTable(tbl: Table): ModuleField {
        let f = ModuleField.empty(ModuleFieldKind.Table);
        f.table = tbl;
        return f;
    }

    pub static fn fromMemory(mem: Memory): ModuleField {
        let f = ModuleField.empty(ModuleFieldKind.Memory);
        f.memory = mem;
        return f;
    }

    pub static fn fromGlobal(glob: Global): ModuleField {
        let f = ModuleField.empty(ModuleFieldKind.Global);
        f.global = glob;
        return f;
    }

    pub static fn fromExport(exp: Export): ModuleField {
        let f = ModuleField.empty(ModuleFieldKind.Export);
        f.export_item = exp;
        return f;
    }

    pub static fn fromStart(st: Start): ModuleField {
        let f = ModuleField.empty(ModuleFieldKind.Start);
        f.start = st;
        return f;
    }

    pub static fn fromElem(el: Elem): ModuleField {
        let f = ModuleField.empty(ModuleFieldKind.Elem);
        f.elem = el;
        return f;
    }

    pub static fn fromData(d: Data): ModuleField {
        let f = ModuleField.empty(ModuleFieldKind.Data);
        f.data = d;
        return f;
    }

    pub static fn fromTag(t: Tag): ModuleField {
        let f = ModuleField.empty(ModuleFieldKind.Tag);
        f.tag = t;
        return f;
    }

    pub static fn fromCustom(c: Custom): ModuleField {
        let f = ModuleField.empty(ModuleFieldKind.Custom);
        f.custom = c;
        return f;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.type_def != null) _.type_def.?.deinit(alloc);
        if (_.rec_group != null) _.rec_group.?.deinit(alloc);
        if (_.import_item != null) _.import_item.?.deinit(alloc);
        if (_.func != null) _.func.?.deinit(alloc);
        if (_.table != null) _.table.?.deinit(alloc);
        if (_.memory != null) _.memory.?.deinit(alloc);
        if (_.global != null) _.global.?.deinit(alloc);
        if (_.elem != null) _.elem.?.deinit(alloc);
        if (_.data != null) _.data.?.deinit(alloc);
        if (_.tag != null) _.tag.?.deinit(alloc);
        if (_.custom != null) _.custom.?.deinit(alloc);
    }
}

/// Whether a `Module` was parsed from textual S-expressions or `(module binary "...")`.
pub enum ModuleKind {
    Text,
    Binary,
}

/// A parsed Core WebAssembly module (`(module ...)`).
pub struct Module {
    pub span: Span,
    pub id: Id?,
    pub name: NameAnnotation?,
    pub kind: ModuleKind,
    pub fields: ManagedVec<ModuleField>,
    pub binary_chunks: ManagedVec<[]const u8>,

    pub static fn initText(span: Span, id: Id?, name: NameAnnotation?): Module {
        return Module {
            span: span,
            id: id,
            name: name,
            kind: ModuleKind.Text,
            fields: ManagedVec<ModuleField>.init(std.heap.page_allocator),
            binary_chunks: ManagedVec<[]const u8>.init(std.heap.page_allocator),
        };
    }

    pub static fn initBinary(span: Span, id: Id?, name: NameAnnotation?): Module {
        return Module {
            span: span,
            id: id,
            name: name,
            kind: ModuleKind.Binary,
            fields: ManagedVec<ModuleField>.init(std.heap.page_allocator),
            binary_chunks: ManagedVec<[]const u8>.init(std.heap.page_allocator),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.fields.items.len) {
            _.fields.items[i].deinit(alloc);
            i += 1;
        }
        _.fields.deinit();
        _.binary_chunks.deinit();
    }
}

/// Parses a single parenthesized `ModuleField`.
pub fn parseModuleField(p: *Parser): ModuleField! {
    let sub = try p.enterParens();
    const span = sub.curSpan();

    // Check custom section annotations first
    if (sub.peekAnnotation(ANN_CUSTOM)) {
        * = try sub.parseAnnotation();
        const c = try parseCustomAnnotationBody(&sub, span);
        return ModuleField.fromCustom(c);
    }
    if (sub.peekAnnotation(ANN_PRODUCERS)) {
        * = try sub.parseAnnotation();
        const c = try parseProducersAnnotationBody(&sub, span);
        return ModuleField.fromCustom(c);
    }
    if (sub.peekAnnotation(ANN_DYLINK_0)) {
        * = try sub.parseAnnotation();
        const c = try parseDylink0AnnotationBody(&sub, span);
        return ModuleField.fromCustom(c);
    }

    const kw = try sub.parseAnyKeyword();
    if (std.mem.eql(u8, kw, "type")) {
        return ModuleField.fromType(try parseTypeDefBody(&sub, span));
    }
    if (std.mem.eql(u8, kw, "rec")) {
        return ModuleField.fromRec(try parseRecGroupBody(&sub, span));
    }
    if (std.mem.eql(u8, kw, "import")) {
        return ModuleField.fromImport(try parseImportBody(&sub, span));
    }
    if (std.mem.eql(u8, kw, "func")) {
        return ModuleField.fromFunc(try parseFuncBody(&sub, span));
    }
    if (std.mem.eql(u8, kw, "table")) {
        return ModuleField.fromTable(try parseTableBody(&sub, span));
    }
    if (std.mem.eql(u8, kw, "memory")) {
        return ModuleField.fromMemory(try parseMemoryBody(&sub, span));
    }
    if (std.mem.eql(u8, kw, "global")) {
        return ModuleField.fromGlobal(try parseGlobalBody(&sub, span));
    }
    if (std.mem.eql(u8, kw, "export")) {
        return ModuleField.fromExport(try parseExportBody(&sub, span));
    }
    if (std.mem.eql(u8, kw, "start")) {
        return ModuleField.fromStart(try parseStartBody(&sub, span));
    }
    if (std.mem.eql(u8, kw, "elem")) {
        return ModuleField.fromElem(try parseElemBody(&sub, span));
    }
    if (std.mem.eql(u8, kw, "data")) {
        return ModuleField.fromData(try parseDataBody(&sub, span));
    }
    if (std.mem.eql(u8, kw, "tag")) {
        return ModuleField.fromTag(try parseTagBody(&sub, span));
    }

    sub.fail("unknown module field keyword");
    return error.UnexpectedToken;
}

/// Parses a Core WebAssembly `Module` after the `module` keyword has been consumed.
pub fn parseModuleAfterKeyword(p: *Parser, span: Span): Module! {
    const alloc = p.alloc();
    const id = try p.tryParseId();
    const name = try p.tryParseNameAnnotation();

    if (p.tryParseKeyword("binary")) {
        let m = Module.initBinary(span, id, name);
        m.binary_chunks.alloc = alloc;
        errdefer m.deinit(alloc);
        while (!p.isEmpty()) {
            const bytes = try p.parseStringBytes();
            try m.binary_chunks.push(bytes);
        }
        return m;
    }

    let m = Module.initText(span, id, name);
    m.fields.alloc = alloc;
    errdefer m.deinit(alloc);
    while (!p.isEmpty()) {
        const field = try parseModuleField(p);
        try m.fields.push(field);
    }
    return m;
}

/// Parses a top-level Core WebAssembly `Module` — either `(module ...)` or abbreviated module fields.
pub fn parseCoreModule(p: *Parser): Module! {
    const alloc = p.alloc();
    if (p.peek2Keyword("module")) {
        let sub = try p.enterParens();
        const span = try sub.parseKeyword("module");
        return try parseModuleAfterKeyword(&sub, span);
    }
    // Abbreviated WAT module without outer `(module ...)` wrapper
    const span = p.curSpan();
    let m = Module.initText(span, null, null);
    m.fields.alloc = alloc;
    errdefer m.deinit(alloc);
    while (!p.isEmpty()) {
        const field = try parseModuleField(p);
        try m.fields.push(field);
    }
    return m;
}
