// Core WebAssembly Custom Sections (`@custom`, `@producers`, `@dylink.0`, `@metadata.code.branch_hint`).
// Ported from crates.io/wast@264.0.0 src/core/custom.rs.

import { Span } from "../error.cp";
import { Parser } from "../parser.cp";
import {
    CustomPlace,
    CustomPlaceKind,
    CustomPlaceAnchor,
    ANN_CUSTOM,
    ANN_PRODUCERS,
    ANN_DYLINK_0,
    ANN_BRANCH_HINT,
} from "../annotation.cp";
import { BinaryWriter } from "../encode.cp";

const std = @import("std");

import { OwnedBytes, ManagedVec } from "cap:col";

/// Discriminant for a parsed custom section in a Core WebAssembly module.
pub enum CustomKind {
    Raw,
    Producers,
    Dylink0,
}

/// A raw `(@custom "name" [(before|after sec)] "bytes"...)` custom section.
pub struct RawCustomSection {
    pub span: Span,
    pub name: []const u8,
    pub place: CustomPlace,
    pub data: ManagedVec<[]const u8>,

    pub static fn init(span: Span, name: []const u8, place: CustomPlace): RawCustomSection {
        return RawCustomSection {
            span: span,
            name: name,
            place: place,
            data: ManagedVec<[]const u8>.init(std.heap.page_allocator),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.data.deinit();
    }

    pub fn encodePayload(alloc: std.mem.Allocator): []u8! {
        let out = OwnedBytes.init(alloc);
        for (chunk of _.data.items) {
            try out.appendSlice(chunk);
        }
        return out.toOwnedSlice();
    }
}

/// A `(name, version)` entry inside a `producers` custom section field.
pub struct ProducerValue {
    pub name: []const u8,
    pub version: []const u8,
}

/// A field inside a `producers` custom section (e.g. `"language"`, `"processed-by"`, `"sdk"`).
pub struct ProducerField {
    pub name: []const u8,
    pub values: ManagedVec<ProducerValue>,

    pub static fn init(name: []const u8): ProducerField {
        return ProducerField {
            name: name,
            values: ManagedVec<ProducerValue>.init(std.heap.page_allocator),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.values.deinit();
    }
}

/// Parsed `(@producers ...)` custom section.
pub struct Producers {
    pub span: Span,
    pub fields: ManagedVec<ProducerField>,

    pub static fn init(span: Span): Producers {
        return Producers {
            span: span,
            fields: ManagedVec<ProducerField>.init(std.heap.page_allocator),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.fields.items.len) {
            _.fields.items[i].deinit(alloc);
            i += 1;
        }
        _.fields.deinit();
    }

    /// Encodes this `producers` section payload (after the `"producers"` custom section name).
    pub fn encodePayload(alloc: std.mem.Allocator): []u8! {
        let w = BinaryWriter.init(alloc);
        errdefer w.deinit();
        try w.writeUsize(_.fields.items.len);
        for (field of _.fields.items) {
            try w.writeName(field.name);
            try w.writeUsize(field.values.items.len);
            for (val of field.values.items) {
                try w.writeName(val.name);
                try w.writeName(val.version);
            }
        }
        return w.toOwnedSlice();
    }
}

/// Memory info subsection for `@dylink.0`.
pub struct Dylink0MemInfo {
    pub memory_size: u32,
    pub memory_alignment: u32,
    pub table_size: u32,
    pub table_alignment: u32,
}

/// Parsed `(@dylink.0 ...)` custom section.
pub struct Dylink0 {
    pub span: Span,
    pub mem_info: Dylink0MemInfo?,
    pub needed: ManagedVec<[]const u8>,

    pub static fn init(span: Span): Dylink0 {
        return Dylink0 {
            span: span,
            mem_info: null,
            needed: ManagedVec<[]const u8>.init(std.heap.page_allocator),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.needed.deinit();
    }

    pub fn encodePayload(alloc: std.mem.Allocator): []u8! {
        let w = BinaryWriter.init(alloc);
        errdefer w.deinit();
        if (mi := _.mem_info) {
            let sub = BinaryWriter.init(alloc);
            defer sub.deinit();
            try sub.writeU32(mi.memory_size);
            try sub.writeU32(mi.memory_alignment);
            try sub.writeU32(mi.table_size);
            try sub.writeU32(mi.table_alignment);
            try w.writeByte(1); // WASM_DYLINK_MEM_INFO
            try w.writeByteVec(sub.bytes());
        }
        if (_.needed.items.len > 0) {
            let sub = BinaryWriter.init(alloc);
            defer sub.deinit();
            try sub.writeUsize(_.needed.items.len);
            for (lib of _.needed.items) {
                try sub.writeName(lib);
            }
            try w.writeByte(2); // WASM_DYLINK_NEEDED
            try w.writeByteVec(sub.bytes());
        }
        return w.toOwnedSlice();
    }
}

/// Unified custom section AST node for Core Modules and Components.
pub struct Custom {
    pub kind: CustomKind,
    pub raw: RawCustomSection,
    pub producers: Producers,
    pub dylink0: Dylink0,

    pub static fn fromRaw(raw: RawCustomSection): Custom {
        return Custom {
            kind: CustomKind.Raw,
            raw: raw,
            producers: Producers.init(raw.span),
            dylink0: Dylink0.init(raw.span),
        };
    }

    pub static fn fromProducers(prod: Producers): Custom {
        return Custom {
            kind: CustomKind.Producers,
            raw: RawCustomSection.init(prod.span, "producers", CustomPlace.end()),
            producers: prod,
            dylink0: Dylink0.init(prod.span),
        };
    }

    pub static fn fromDylink0(dl: Dylink0): Custom {
        return Custom {
            kind: CustomKind.Dylink0,
            raw: RawCustomSection.init(dl.span, "dylink.0", CustomPlace.before(CustomPlaceAnchor.First)),
            producers: Producers.init(dl.span),
            dylink0: dl,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.raw.deinit(alloc);
        _.producers.deinit(alloc);
        _.dylink0.deinit(alloc);
    }

    pub fn name(): []const u8 {
        return switch (_.kind) {
            CustomKind.Raw => _.raw.name,
            CustomKind.Producers => "producers",
            CustomKind.Dylink0 => "dylink.0",
        };
    }

    pub fn place(): CustomPlace {
        return switch (_.kind) {
            CustomKind.Raw => _.raw.place,
            CustomKind.Producers => CustomPlace.end(),
            CustomKind.Dylink0 => CustomPlace.before(CustomPlaceAnchor.First),
        };
    }

    pub fn encodePayload(alloc: std.mem.Allocator): []u8! {
        return switch (_.kind) {
            CustomKind.Raw => _.raw.encodePayload(alloc),
            CustomKind.Producers => _.producers.encodePayload(alloc),
            CustomKind.Dylink0 => _.dylink0.encodePayload(alloc),
        };
    }
}

/// Parses an `(@custom ...)` body (after `@custom` annotation token).
pub fn parseCustomAnnotationBody(p: *Parser, span: Span): Custom! {
    const alloc = p.alloc();
    const name = try p.parseString();
    let place = CustomPlace.end();

    if (p.peek2Keyword("before") || p.peek2Keyword("after")) {
        let psub = try p.enterParens();
        const is_before = psub.tryParseKeyword("before");
        if (!is_before) {
            * = try psub.parseKeyword("after");
        }
        const anchor_kw = try psub.parseAnyKeyword();
        const anchor_opt = CustomPlace.parseAnchor(anchor_kw);
        if (anchor_opt == null) {
            psub.fail("unknown section anchor in @custom placement");
            return error.UnexpectedToken;
        }
        const anchor = anchor_opt.?;
        try psub.expectEmpty();
        place = if (is_before) CustomPlace.before(anchor) else CustomPlace.after(anchor);
    }

    let raw = RawCustomSection.init(span, name, place);
    raw.data.alloc = alloc;
    errdefer raw.deinit(alloc);
    while (!p.isEmpty()) {
        const bytes = try p.parseStringBytes();
        try raw.data.push(bytes);
    }
    return Custom.fromRaw(raw);
}

/// Parses an `(@producers ...)` body (after `@producers` annotation token).
pub fn parseProducersAnnotationBody(p: *Parser, span: Span): Custom! {
    const alloc = p.alloc();
    let prod = Producers.init(span);
    prod.fields.alloc = alloc;
    errdefer prod.deinit(alloc);

    while (!p.isEmpty()) {
        let fsub = try p.enterParens();
        const field_name = try fsub.parseAnyKeyword();
        const val_name = try fsub.parseString();
        const val_ver = try fsub.parseString();
        try fsub.expectEmpty();

        // Append to existing field with same name, or create new field
        let found: bool = false;
        let i: usize = 0;
        while (i < prod.fields.items.len) {
            if (std.mem.eql(u8, prod.fields.items[i].name, field_name)) {
                try prod.fields.items[i].values.push(ProducerValue { name: val_name, version: val_ver });
                found = true;
                break;
            }
            i += 1;
        }
        if (!found) {
            let f = ProducerField.init(field_name);
            f.values.alloc = alloc;
            errdefer f.deinit(alloc);
            try f.values.push(ProducerValue { name: val_name, version: val_ver });
            try prod.fields.push(f);
        }
    }
    return Custom.fromProducers(prod);
}

/// Parses an `(@dylink.0 ...)` body (after `@dylink.0` annotation token).
pub fn parseDylink0AnnotationBody(p: *Parser, span: Span): Custom! {
    const alloc = p.alloc();
    let dl = Dylink0.init(span);
    dl.needed.alloc = alloc;
    errdefer dl.deinit(alloc);

    while (!p.isEmpty()) {
        let sub = try p.enterParens();
        if (sub.tryParseKeyword("mem-info")) {
            let mi = Dylink0MemInfo {
                memory_size: 0,
                memory_alignment: 0,
                table_size: 0,
                table_alignment: 0,
            };
            while (!sub.isEmpty()) {
                let kv = try sub.enterParens();
                if (kv.tryParseKeyword("memory")) {
                    mi.memory_size = try kv.parseU32();
                    if (kv.peekInteger()) mi.memory_alignment = try kv.parseU32();
                } else if (kv.tryParseKeyword("table")) {
                    mi.table_size = try kv.parseU32();
                    if (kv.peekInteger()) mi.table_alignment = try kv.parseU32();
                } else {
                    kv.fail("unexpected dylink.0 mem-info field");
                    return error.UnexpectedToken;
                }
                try kv.expectEmpty();
            }
            dl.mem_info = mi;
        } else if (sub.tryParseKeyword("needed")) {
            while (!sub.isEmpty()) {
                const lib = try sub.parseString();
                try dl.needed.push(lib);
            }
        } else {
            // Skip unknown dylink.0 subsections gracefully
            while (!sub.isEmpty()) {
                try sub.skipBalanced();
            }
        }
    }
    return Custom.fromDylink0(dl);
}
