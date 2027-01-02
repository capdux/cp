// WebAssembly text format annotations (`@name`, `@custom`, `@producers`, `@dylink.0`,
// `@metadata.code.branch_hint`, `@compilation_hints`).
// Ported from crates.io/wast@264.0.0 src/lib.rs annotation module.

import { Span } from "./error.cp";
import { ManagedVec } from "cap:col";

const std = @import("std");

/// Standard well-known WAT annotation names.
pub const ANN_NAME: []const u8 = "name";
pub const ANN_CUSTOM: []const u8 = "custom";
pub const ANN_PRODUCERS: []const u8 = "producers";
pub const ANN_DYLINK_0: []const u8 = "dylink.0";
pub const ANN_BRANCH_HINT: []const u8 = "metadata.code.branch_hint";
pub const ANN_COMPILATION_HINTS: []const u8 = "metadata.code.compilation_hints";

/// Classification of a recognized WAT annotation.
pub enum AnnotationKind {
    Name,
    Custom,
    Producers,
    Dylink0,
    BranchHint,
    CompilationHints,
    Unknown,
}

/// Classifies an annotation name string (without leading `@`).
pub fn classifyAnnotation(name: []const u8): AnnotationKind {
    if (std.mem.eql(u8, name, ANN_NAME)) return AnnotationKind.Name;
    if (std.mem.eql(u8, name, ANN_CUSTOM)) return AnnotationKind.Custom;
    if (std.mem.eql(u8, name, ANN_PRODUCERS)) return AnnotationKind.Producers;
    if (std.mem.eql(u8, name, ANN_DYLINK_0)) return AnnotationKind.Dylink0;
    if (std.mem.eql(u8, name, ANN_BRANCH_HINT)) return AnnotationKind.BranchHint;
    if (std.mem.eql(u8, name, ANN_COMPILATION_HINTS)) return AnnotationKind.CompilationHints;
    return AnnotationKind.Unknown;
}

/// Custom section placement specifier used by `(@custom "name" (before|after sec) ...)`.
pub enum CustomPlaceKind {
    Before,
    After,
    End,
}

/// Section anchor for custom section placement.
pub enum CustomPlaceAnchor {
    Type,
    Import,
    Func,
    Table,
    Memory,
    Global,
    Export,
    Start,
    Elem,
    Code,
    Data,
    Tag,
    First,
    Last,
}

/// Parsed placement directive for `@custom` sections.
pub struct CustomPlace {
    pub kind: CustomPlaceKind,
    pub anchor: CustomPlaceAnchor,

    pub static fn end(): CustomPlace {
        return CustomPlace {
            kind: CustomPlaceKind.End,
            anchor: CustomPlaceAnchor.Last,
        };
    }

    pub static fn before(anchor: CustomPlaceAnchor): CustomPlace {
        return CustomPlace {
            kind: CustomPlaceKind.Before,
            anchor: anchor,
        };
    }

    pub static fn after(anchor: CustomPlaceAnchor): CustomPlace {
        return CustomPlace {
            kind: CustomPlaceKind.After,
            anchor: anchor,
        };
    }

    /// Parses a section anchor keyword (e.g. `"type"`, `"import"`, `"code"`, `"first"`, `"last"`).
    pub static fn parseAnchor(kw: []const u8): CustomPlaceAnchor? {
        if (std.mem.eql(u8, kw, "type")) return CustomPlaceAnchor.Type;
        if (std.mem.eql(u8, kw, "import")) return CustomPlaceAnchor.Import;
        if (std.mem.eql(u8, kw, "func")) return CustomPlaceAnchor.Func;
        if (std.mem.eql(u8, kw, "table")) return CustomPlaceAnchor.Table;
        if (std.mem.eql(u8, kw, "memory")) return CustomPlaceAnchor.Memory;
        if (std.mem.eql(u8, kw, "global")) return CustomPlaceAnchor.Global;
        if (std.mem.eql(u8, kw, "export")) return CustomPlaceAnchor.Export;
        if (std.mem.eql(u8, kw, "start")) return CustomPlaceAnchor.Start;
        if (std.mem.eql(u8, kw, "elem")) return CustomPlaceAnchor.Elem;
        if (std.mem.eql(u8, kw, "code")) return CustomPlaceAnchor.Code;
        if (std.mem.eql(u8, kw, "data")) return CustomPlaceAnchor.Data;
        if (std.mem.eql(u8, kw, "tag")) return CustomPlaceAnchor.Tag;
        if (std.mem.eql(u8, kw, "first")) return CustomPlaceAnchor.First;
        if (std.mem.eql(u8, kw, "last")) return CustomPlaceAnchor.Last;
        return null;
    }
}

/// Registry tracking which annotations are currently enabled in a parser session.
/// Unregistered annotations are automatically skipped by the parser per the annotations proposal.
pub struct AnnotationRegistry {
    pub registered: ManagedVec<[]const u8>?,

    pub static fn init(): AnnotationRegistry {
        return AnnotationRegistry {
            registered: null,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        if (_.registered != null) {
            _.registered.?.deinit();
            _.registered = null;
        }
    }

    /// Registers an annotation name so the parser will surface it rather than skipping it.
    pub fn register(*_, alloc: std.mem.Allocator, name: []const u8): void! {
        if (!_.isRegistered(name)) {
            if (_.registered == null) {
                _.registered = ManagedVec<[]const u8>.init(alloc);
            }
            try _.registered.?.push(name);
        }
    }

    /// Registers all standard WebAssembly annotations (`@name`, `@custom`, `@producers`, `@dylink.0`, `@metadata.code.branch_hint`).
    pub fn registerStandard(*_, alloc: std.mem.Allocator): void! {
        try _.register(alloc, ANN_NAME);
        try _.register(alloc, ANN_CUSTOM);
        try _.register(alloc, ANN_PRODUCERS);
        try _.register(alloc, ANN_DYLINK_0);
        try _.register(alloc, ANN_BRANCH_HINT);
        try _.register(alloc, ANN_COMPILATION_HINTS);
    }

    /// Returns true if `name` is registered.
    pub fn isRegistered(name: []const u8): bool {
        if (reg := _.registered) {
            for (item of reg.items) {
                if (std.mem.eql(u8, item, name)) return true;
            }
        }
        return false;
    }

    /// Unregisters a previously registered annotation.
    pub fn unregister(*_, name: []const u8) {
        if (_.registered == null) return;
        let i: usize = 0;
        while (i < _.registered.?.items.len) {
            if (std.mem.eql(u8, _.registered.?.items[i], name)) {
                * = _.registered.?.swapRemove(i);
                return;
            }
            i += 1;
        }
    }
}

/// Branch hint value for `@metadata.code.branch_hint`.
pub struct BranchHint {
    pub span: Span,
    pub likely: bool,
    pub func_index: u32,
    pub byte_offset: u32,

    pub static fn init(span: Span, likely: bool): BranchHint {
        return BranchHint {
            span: span,
            likely: likely,
            func_index: 0,
            byte_offset: 0,
        };
    }
}
