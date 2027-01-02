// WebAssembly Component Model top-level `Component`, `ComponentField`, and unified `Wat` AST & parsers.
// Ported from crates.io/wast@264.0.0 src/component/component.rs and src/wat.rs.

import { Span } from "../error.cp";
import { Id, NameAnnotation } from "../token.cp";
import { Parser } from "../parser.cp";
import { ANN_CUSTOM, ANN_PRODUCERS } from "../annotation.cp";
import { Module, parseCoreModule, parseModuleAfterKeyword } from "../core/module.cp";
import { Custom, parseCustomAnnotationBody, parseProducersAnnotationBody } from "../core/custom.cp";
import {
    ComponentTypeDef,
    CoreTypeDef,
    parseComponentTypeDefBody,
    parseCoreTypeDefBody,
} from "./types.cp";
import { CanonicalFunc, parseCanonBody } from "./func.cp";
import {
    CoreInstance,
    ComponentInstance,
    Alias,
    parseCoreInstanceBody,
    parseComponentInstanceBody,
    parseAliasBody,
} from "./instance.cp";
import {
    ComponentImport,
    ComponentExport,
    ComponentStartFunction,
    parseComponentImportBody,
    parseComponentExportBody,
    parseComponentStartBody,
} from "./import_export.cp";
import { ManagedVec } from "cap:col";

const std = @import("std");

/// Discriminant for a `ComponentField` inside a WebAssembly Component Model `(component ...)`.
pub enum ComponentFieldKind {
    CoreModule,
    CoreInstance,
    CoreType,
    Type,
    Canon,
    Alias,
    Instance,
    Import,
    Export,
    Start,
    NestedComponent,
    Custom,
}

/// A single field inside a Component Model `(component ...)` AST.
pub struct ComponentField {
    pub kind: ComponentFieldKind,
    pub core_module: Module?,
    pub core_instance: CoreInstance?,
    pub core_type: CoreTypeDef?,
    pub comp_type: ComponentTypeDef?,
    pub canon: CanonicalFunc?,
    pub alias: Alias?,
    pub instance: ComponentInstance?,
    pub import_item: ComponentImport?,
    pub export_item: ComponentExport?,
    pub start: ComponentStartFunction?,
    pub nested_comp_bytes: ([]const u8)?,
    pub custom: Custom?,

    pub static fn empty(kind: ComponentFieldKind): ComponentField {
        return ComponentField {
            kind: kind,
            core_module: null,
            core_instance: null,
            core_type: null,
            comp_type: null,
            canon: null,
            alias: null,
            instance: null,
            import_item: null,
            export_item: null,
            start: null,
            nested_comp_bytes: null,
            custom: null,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.core_module != null) _.core_module.?.deinit(alloc);
        if (_.core_instance != null) _.core_instance.?.deinit(alloc);
        if (_.core_type != null) _.core_type.?.deinit(alloc);
        if (_.comp_type != null) _.comp_type.?.deinit(alloc);
        if (_.canon != null) _.canon.?.deinit(alloc);
        if (_.instance != null) _.instance.?.deinit(alloc);
        if (_.import_item != null) _.import_item.?.deinit(alloc);
        if (_.export_item != null) _.export_item.?.deinit(alloc);
        if (_.start != null) _.start.?.deinit(alloc);
        if (_.custom != null) _.custom.?.deinit(alloc);
    }
}

/// Whether a `Component` was parsed from textual S-expressions or `(component binary "...")`.
pub enum ComponentKind {
    Text,
    Binary,
}

/// A parsed WebAssembly Component Model `(component ...)`.
pub struct Component {
    pub span: Span,
    pub id: Id?,
    pub name: NameAnnotation?,
    pub kind: ComponentKind,
    pub fields: ManagedVec<ComponentField>,
    pub binary_chunks: ManagedVec<[]const u8>,

    pub static fn initText(span: Span, id: Id?, name: NameAnnotation?): Component {
        return Component {
            span: span,
            id: id,
            name: name,
            kind: ComponentKind.Text,
            fields: ManagedVec<ComponentField>.init(std.heap.page_allocator),
            binary_chunks: ManagedVec<[]const u8>.init(std.heap.page_allocator),
        };
    }

    pub static fn initBinary(span: Span, id: Id?, name: NameAnnotation?): Component {
        return Component {
            span: span,
            id: id,
            name: name,
            kind: ComponentKind.Binary,
            fields: ManagedVec<ComponentField>.init(std.heap.page_allocator),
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

/// Parses a single parenthesized `ComponentField`.
pub fn parseComponentField(p: *Parser): ComponentField! {
    let sub = try p.enterParens();
    const span = sub.curSpan();

    if (sub.peekAnnotation(ANN_CUSTOM)) {
        * = try sub.parseAnnotation();
        let f = ComponentField.empty(ComponentFieldKind.Custom);
        f.custom = try parseCustomAnnotationBody(&sub, span);
        return f;
    }
    if (sub.peekAnnotation(ANN_PRODUCERS)) {
        * = try sub.parseAnnotation();
        let f = ComponentField.empty(ComponentFieldKind.Custom);
        f.custom = try parseProducersAnnotationBody(&sub, span);
        return f;
    }

    const kw = try sub.parseAnyKeyword();
    if (std.mem.eql(u8, kw, "core")) {
        const sub_kw = try sub.parseAnyKeyword();
        if (std.mem.eql(u8, sub_kw, "module")) {
            let f = ComponentField.empty(ComponentFieldKind.CoreModule);
            f.core_module = try parseModuleAfterKeyword(&sub, span);
            return f;
        }
        if (std.mem.eql(u8, sub_kw, "instance")) {
            let f = ComponentField.empty(ComponentFieldKind.CoreInstance);
            f.core_instance = try parseCoreInstanceBody(&sub, span);
            return f;
        }
        if (std.mem.eql(u8, sub_kw, "type")) {
            let f = ComponentField.empty(ComponentFieldKind.CoreType);
            f.core_type = try parseCoreTypeDefBody(&sub, span);
            return f;
        }
        sub.fail("expected 'module', 'instance', or 'type' after 'core'");
        return error.UnexpectedToken;
    }

    if (std.mem.eql(u8, kw, "type")) {
        let f = ComponentField.empty(ComponentFieldKind.Type);
        f.comp_type = try parseComponentTypeDefBody(&sub, span);
        return f;
    }
    if (std.mem.eql(u8, kw, "canon")) {
        let f = ComponentField.empty(ComponentFieldKind.Canon);
        f.canon = try parseCanonBody(&sub, span);
        return f;
    }
    if (std.mem.eql(u8, kw, "alias")) {
        let f = ComponentField.empty(ComponentFieldKind.Alias);
        f.alias = try parseAliasBody(&sub, span);
        return f;
    }
    if (std.mem.eql(u8, kw, "instance")) {
        let f = ComponentField.empty(ComponentFieldKind.Instance);
        f.instance = try parseComponentInstanceBody(&sub, span);
        return f;
    }
    if (std.mem.eql(u8, kw, "import")) {
        let f = ComponentField.empty(ComponentFieldKind.Import);
        f.import_item = try parseComponentImportBody(&sub, span);
        return f;
    }
    if (std.mem.eql(u8, kw, "export")) {
        let f = ComponentField.empty(ComponentFieldKind.Export);
        f.export_item = try parseComponentExportBody(&sub, span);
        return f;
    }
    if (std.mem.eql(u8, kw, "start")) {
        let f = ComponentField.empty(ComponentFieldKind.Start);
        f.start = try parseComponentStartBody(&sub, span);
        return f;
    }

    sub.fail("unknown component field keyword");
    return error.UnexpectedToken;
}

/// Parses a `Component` after the `component` keyword has been consumed.
pub fn parseComponentAfterKeyword(p: *Parser, span: Span): Component! {
    const alloc = p.alloc();
    const id = try p.tryParseId();
    const name = try p.tryParseNameAnnotation();

    if (p.tryParseKeyword("binary")) {
        let comp = Component.initBinary(span, id, name);
        comp.binary_chunks.alloc = alloc;
        errdefer comp.deinit(alloc);
        while (!p.isEmpty()) {
            try comp.binary_chunks.push(try p.parseStringBytes());
        }
        return comp;
    }

    let comp = Component.initText(span, id, name);
    comp.fields.alloc = alloc;
    errdefer comp.deinit(alloc);
    while (!p.isEmpty()) {
        const field = try parseComponentField(p);
        try comp.fields.push(field);
    }
    return comp;
}

/// Parses a top-level Component Model `(component ...)`.
pub fn parseComponent(p: *Parser): Component! {
    let sub = try p.enterParens();
    const span = try sub.parseKeyword("component");
    return try parseComponentAfterKeyword(&sub, span);
}

/// Discriminant for a unified `Wat` document (either a Core `Module` or a `Component`).
pub enum WatKind {
    Module,
    Component,
}

/// Unified WebAssembly Text document (`Wat`) representing either a Core `Module` or a `Component`.
pub struct Wat {
    pub kind: WatKind,
    pub module: Module?,
    pub component: Component?,

    pub static fn fromModule(m: Module): Wat {
        return Wat {
            kind: WatKind.Module,
            module: m,
            component: null,
        };
    }

    pub static fn fromComponent(c: Component): Wat {
        return Wat {
            kind: WatKind.Component,
            module: null,
            component: c,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.module != null) _.module.?.deinit(alloc);
        if (_.component != null) _.component.?.deinit(alloc);
    }
}

/// Parses either a Core WebAssembly `Module` or a Component Model `Component`.
pub fn parseWatDoc(p: *Parser): Wat! {
    if (p.peek2Keyword("component")) {
        return Wat.fromComponent(try parseComponent(p));
    }
    return Wat.fromModule(try parseCoreModule(p));
}
