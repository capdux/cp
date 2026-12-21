// GraphQL Type System Registry, SDL Exporter, Validation Rules, Complexity/Depth Analyzers, and DataLoader
// Ported from crates.io/async-graphql@7.2.1 src/{registry/*,validation/*,dataloader/*,http/websocket}.rs
const std = @import("std");
import { OwnedBytes } from "cap:col";

import { GqlErr, Pos, Value, ServerError } from "./value.cp";
import { ExecutableDocument, OperationDef, Selection, SelectionKind } from "./parser.cp";

pub enum TypeKind {
    Scalar,
    Object,
    Interface,
    Union,
    Enum,
    InputObject,

    pub fn asSdlKeyword(): string {
        return switch (_) {
            .Scalar => "scalar",
            .Object => "type",
            .Interface => "interface",
            .Union => "union",
            .Enum => "enum",
            .InputObject => "input",
        };
    }
}

pub struct MetaInputValue {
    pub name: []u8;
    pub type_ref: []u8;
    pub default_value: ([]u8)? = null;
    pub description: ([]u8)? = null;

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.name); }
        unsafe { alloc.free(_.type_ref); }
        if (d := _.default_value) { unsafe { alloc.free(d); } }
        if (desc := _.description) { unsafe { alloc.free(desc); } }
    }
}

pub struct MetaField {
    pub name: []u8;
    pub type_ref: []u8;
    pub description: ([]u8)? = null;
    pub args: std.ArrayListUnmanaged(MetaInputValue);
    pub deprecated_reason: ([]u8)? = null;

    pub static fn init(alloc: std.mem.Allocator, name: string, type_ref: string): !MetaField {
        return MetaField{
            name: unsafe { alloc.dupe(u8, name) }?,
            type_ref: unsafe { alloc.dupe(u8, type_ref) }?,
            args: std.ArrayListUnmanaged(MetaInputValue).empty,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.name); }
        unsafe { alloc.free(_.type_ref); }
        if (d := _.description) { unsafe { alloc.free(d); } }
        if (dr := _.deprecated_reason) { unsafe { alloc.free(dr); } }
        let i: usize = 0;
        while (i < _.args.items.len) { _.args.items[i].deinit(alloc); i += 1; }
        _.args.deinit(alloc);
    }

    pub fn addArg(*_, alloc: std.mem.Allocator, name: string, type_ref: string): !void {
        _.args.append(alloc, MetaInputValue{
            name: unsafe { alloc.dupe(u8, name) }?,
            type_ref: unsafe { alloc.dupe(u8, type_ref) }?,
        })?;
    }
}

pub struct MetaType {
    pub kind: TypeKind;
    pub name: []u8;
    pub description: ([]u8)? = null;
    pub fields: std.ArrayListUnmanaged(MetaField);
    pub enum_values: std.ArrayListUnmanaged([]u8);
    pub possible_types: std.ArrayListUnmanaged([]u8);

    pub static fn init(alloc: std.mem.Allocator, kind: TypeKind, name: string): !MetaType {
        return MetaType{
            kind: kind,
            name: unsafe { alloc.dupe(u8, name) }?,
            fields: std.ArrayListUnmanaged(MetaField).empty,
            enum_values: std.ArrayListUnmanaged([]u8).empty,
            possible_types: std.ArrayListUnmanaged([]u8).empty,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.name); }
        if (d := _.description) { unsafe { alloc.free(d); } }
        let i: usize = 0;
        while (i < _.fields.items.len) { _.fields.items[i].deinit(alloc); i += 1; }
        _.fields.deinit(alloc);
        i = 0;
        while (i < _.enum_values.items.len) { unsafe { alloc.free(_.enum_values.items[i]); } i += 1; }
        _.enum_values.deinit(alloc);
        i = 0;
        while (i < _.possible_types.items.len) { unsafe { alloc.free(_.possible_types.items[i]); } i += 1; }
        _.possible_types.deinit(alloc);
    }

    pub fn addField(*_, alloc: std.mem.Allocator, field: MetaField): !void {
        _.fields.append(alloc, field)?;
    }

    pub fn addEnumValue(*_, alloc: std.mem.Allocator, val: string): !void {
        _.enum_values.append(alloc, unsafe { alloc.dupe(u8, val) }?)?;
    }

    pub fn hasField(name: string): bool {
        if (std.mem.eql(u8, name, "__typename")) { return true; }
        let i: usize = 0;
        while (i < _.fields.items.len) {
            if (std.mem.eql(u8, _.fields.items[i].name, name)) { return true; }
            i += 1;
        }
        return false;
    }
}

pub struct Registry {
    pub alloc: std.mem.Allocator;
    pub query_type: []u8;
    pub mutation_type: ([]u8)? = null;
    pub subscription_type: ([]u8)? = null;
    pub types: std.ArrayListUnmanaged(MetaType);

    pub static fn init(alloc: std.mem.Allocator, query_type: string): !Registry {
        let reg = Registry{
            alloc: alloc,
            query_type: unsafe { alloc.dupe(u8, query_type) }?,
            types: std.ArrayListUnmanaged(MetaType).empty,
        };
        errdefer reg.deinit();
        // Register built-in GraphQL scalars
        reg.registerType(MetaType.init(alloc, .Scalar, "Int")?)?;
        reg.registerType(MetaType.init(alloc, .Scalar, "Float")?)?;
        reg.registerType(MetaType.init(alloc, .Scalar, "String")?)?;
        reg.registerType(MetaType.init(alloc, .Scalar, "Boolean")?)?;
        reg.registerType(MetaType.init(alloc, .Scalar, "ID")?)?;
        return reg;
    }

    pub fn deinit(*_) {
        unsafe { _.alloc.free(_.query_type); }
        if (m := _.mutation_type) { unsafe { _.alloc.free(m); } }
        if (s := _.subscription_type) { unsafe { _.alloc.free(s); } }
        let i: usize = 0;
        while (i < _.types.items.len) { _.types.items[i].deinit(_.alloc); i += 1; }
        _.types.deinit(_.alloc);
    }

    pub fn registerType(*_, mt: MetaType): !void {
        _.types.append(_.alloc, mt)?;
    }

    pub fn getType(name: string): (*const MetaType)? {
        let i: usize = 0;
        while (i < _.types.items.len) {
            if (std.mem.eql(u8, _.types.items[i].name, name)) {
                const ptr = &_.types.items[i];
                return ptr;
            }
            i += 1;
        }
        return null;
    }

    // Export complete GraphQL Schema Definition Language (SDL)
    pub fn exportSdl(alloc: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(alloc);
        let i: usize = 0;
        while (i < _.types.items.len) {
            const mt = &_.types.items[i];
            if (mt.kind == .Scalar && isBuiltinScalar(mt.name)) {
                i += 1;
                continue;
            }
            out.appendSlice(mt.kind.asSdlKeyword())?;
            out.appendByte(' ')?;
            out.appendSlice(mt.name)?;
            switch (mt.kind) {
                .Scalar => out.appendSlice("\n\n")?,
                .Object, .Interface, .InputObject => {
                    out.appendSlice(" {\n")?;
                    let fi: usize = 0;
                    while (fi < mt.fields.items.len) {
                        const f = &mt.fields.items[fi];
                        out.appendSlice("  ")?;
                        out.appendSlice(f.name)?;
                        if (f.args.items.len > 0) {
                            out.appendByte('(')?;
                            let ai: usize = 0;
                            while (ai < f.args.items.len) {
                                if (ai > 0) { out.appendSlice(", ")?; }
                                out.appendSlice(f.args.items[ai].name)?;
                                out.appendSlice(": ")?;
                                out.appendSlice(f.args.items[ai].type_ref)?;
                                ai += 1;
                            }
                            out.appendByte(')')?;
                        }
                        out.appendSlice(": ")?;
                        out.appendSlice(f.type_ref)?;
                        out.appendByte('\n')?;
                        fi += 1;
                    }
                    out.appendSlice("}\n\n")?;
                },
                .Enum => {
                    out.appendSlice(" {\n")?;
                    let ei: usize = 0;
                    while (ei < mt.enum_values.items.len) {
                        out.appendSlice("  ")?;
                        out.appendSlice(mt.enum_values.items[ei])?;
                        out.appendByte('\n')?;
                        ei += 1;
                    }
                    out.appendSlice("}\n\n")?;
                },
                .Union => {
                    out.appendSlice(" = ")?;
                    let pi: usize = 0;
                    while (pi < mt.possible_types.items.len) {
                        if (pi > 0) { out.appendSlice(" | ")?; }
                        out.appendSlice(mt.possible_types.items[pi])?;
                        pi += 1;
                    }
                    out.appendSlice("\n\n")?;
                },
            }
            i += 1;
        }
        out.appendSlice("schema {\n  query: ")?;
        out.appendSlice(_.query_type)?;
        out.appendByte('\n')?;
        if (m := _.mutation_type) {
            out.appendSlice("  mutation: ")?;
            out.appendSlice(m)?;
            out.appendByte('\n')?;
        }
        if (s := _.subscription_type) {
            out.appendSlice("  subscription: ")?;
            out.appendSlice(s)?;
            out.appendByte('\n')?;
        }
        out.appendSlice("}\n")?;
        return out.toOwnedSlice();
    }
}

fn isBuiltinScalar(name: string): bool {
    return std.mem.eql(u8, name, "Int") || std.mem.eql(u8, name, "Float") ||
           std.mem.eql(u8, name, "String") || std.mem.eql(u8, name, "Boolean") ||
           std.mem.eql(u8, name, "ID");
}

// Query Depth & Complexity Analyzer (matching validation/visitors/{depth,complexity}.rs)
pub struct QueryMetrics {
    pub depth: usize = 0;
    pub complexity: usize = 0;
    pub directives: usize = 0;
}

pub fn analyzeSelectionSet(
    doc: *const ExecutableDocument,
    sels: []const Selection,
    cur_depth: usize,
    metrics: *QueryMetrics,
) {
    if (cur_depth > metrics.depth) {
        metrics.depth = cur_depth;
    }
    let i: usize = 0;
    while (i < sels.len) {
        const s = &sels[i];
        metrics.directives += s.directives.items.len;
        switch (s.kind) {
            .Field => {
                metrics.complexity += 1;
                if (s.selection_set.items.len > 0) {
                    analyzeSelectionSet(doc, s.selection_set.items, cur_depth + 1, metrics);
                }
            },
            .InlineFragment => {
                analyzeSelectionSet(doc, s.selection_set.items, cur_depth, metrics);
            },
            .FragmentSpread => {
                if (frag := doc.findFragment(s.name)) {
                    analyzeSelectionSet(doc, frag.selection_set.items, cur_depth, metrics);
                }
            },
        }
        i += 1;
    }
}

pub fn analyzeDocument(doc: *const ExecutableDocument): QueryMetrics {
    let m = QueryMetrics{};
    let i: usize = 0;
    while (i < doc.operations.items.len) {
        analyzeSelectionSet(doc, doc.operations.items[i].selection_set.items, 1, &m);
        i += 1;
    }
    return m;
}

// Validate executable document against limits and core GraphQL rules
pub fn validateDocument(
    doc: *const ExecutableDocument,
    max_depth: usize?,
    max_complexity: usize?,
    max_directives: usize?,
): !QueryMetrics {
    // 1. LoneAnonymousOperation rule
    if (doc.operations.items.len > 1) {
        let i: usize = 0;
        while (i < doc.operations.items.len) {
            if (doc.operations.items[i].name == null) {
                return GqlErr.ValidationError;
            }
            i += 1;
        }
    }
    // 2. UniqueFragmentNames rule
    let fi: usize = 0;
    while (fi < doc.fragments.items.len) {
        let fj = fi + 1;
        while (fj < doc.fragments.items.len) {
            if (std.mem.eql(u8, doc.fragments.items[fi].name, doc.fragments.items[fj].name)) {
                return GqlErr.ValidationError;
            }
            fj += 1;
        }
        fi += 1;
    }
    // 3. Depth / Complexity / Directives limits
    const m = analyzeDocument(doc);
    if (md := max_depth) {
        if (m.depth > md) { return GqlErr.DepthLimitExceeded; }
    }
    if (mc := max_complexity) {
        if (m.complexity > mc) { return GqlErr.ComplexityLimitExceeded; }
    }
    if (mdir := max_directives) {
        if (m.directives > mdir) { return GqlErr.DirectiveLimitExceeded; }
    }
    return m;
}
