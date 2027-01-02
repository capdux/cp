// Component Model `ItemRef`, `CoreItemRef`, chained export alias expansion,
// and Component AST pretty-printer.
// Ported from crates.io/wast@264.0.0 src/component/item_ref.rs.

import { Span } from "../error.cp";
import { Id, Index, IndexKind } from "../token.cp";
import { Parser } from "../parser.cp";
import { Gensym } from "../names.cp";
import { ComponentSort, Alias, AliasTargetKind, parseComponentSort } from "./instance.cp";
import { Component, ComponentKind, ComponentField, ComponentFieldKind } from "./component.cp";
import { ManagedVec } from "cap:col";

const std = @import("std");

/// A Component Model item reference with optional chained export names:
/// e.g. `(func $f)` or `(func $inst "a" "b")` which desugars into `alias export` chains.
pub struct ItemRef {
    pub kind: ComponentSort,
    pub idx: Index,
    pub export_names: ManagedVec<[]const u8>,

    pub static fn init(kind: ComponentSort, idx: Index): ItemRef {
        return ItemRef {
            kind: kind,
            idx: idx,
            export_names: ManagedVec<[]const u8>.init(std.heap.page_allocator),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.export_names.deinit();
    }

    pub fn isChained(): bool {
        return _.export_names.items.len > 0;
    }

    /// Expands a chained `ItemRef` into a sequence of `Alias` fields appended to `out`,
    /// returning the final resolved `Index` pointing to the leaf item.
    pub fn expandInto(
        *_,
        alloc: std.mem.Allocator,
        span: Span,
        gensym: *Gensym,
        out: *ManagedVec<ComponentField>,
    ): Index! {
        if (_.export_names.items.len == 0) {
            return _.idx;
        }
        if (out.buf.len == 0) out.alloc = alloc;
        let cur_inst = _.idx;
        let i: usize = 0;
        while (i < _.export_names.items.len) {
            const is_last = (i + 1 == _.export_names.items.len);
            const alias_id = gensym.gen(span);
            let al = Alias.init(span);
            al.id = alias_id;
            al.target_kind = AliasTargetKind.Export;
            al.instance_idx = cur_inst;
            al.export_name = _.export_names.items[i];
            al.sort = if (is_last) _.kind else ComponentSort.Instance;

            let f = ComponentField.empty(ComponentFieldKind.Alias);
            f.alias = al;
            try out.push(f);
            cur_inst = Index.fromId(alias_id);
            i += 1;
        }
        return cur_inst;
    }
}

/// Parses a Component Model `ItemRef`: `(sort $idx ["export1" "export2" ...])`.
pub fn parseItemRef(p: *Parser): ItemRef! {
    const alloc = p.alloc();
    let sub = try p.enterParens();
    const sort = try parseComponentSort(&sub);
    const idx = try sub.parseIndex();
    let ref_val = ItemRef.init(sort, idx);
    ref_val.export_names.alloc = alloc;
    errdefer ref_val.deinit(alloc);
    while (!sub.isEmpty()) {
        try ref_val.export_names.push(try sub.parseString());
    }
    return ref_val;
}

/// A Core item reference inside a Component Model: `(core func $f)` or `(core func $inst "name")`.
pub struct CoreItemRef {
    pub kind: ComponentSort,
    pub idx: Index,
    pub export_name: ([]const u8)?,

    pub static fn init(kind: ComponentSort, idx: Index, export_name: ([]const u8)?): CoreItemRef {
        return CoreItemRef {
            kind: kind,
            idx: idx,
            export_name: export_name,
        };
    }

    /// Expands a `(core sort $inst "name")` reference into an `alias core export` field if needed.
    pub fn expandInto(
        *_,
        alloc: std.mem.Allocator,
        span: Span,
        gensym: *Gensym,
        out: *ManagedVec<ComponentField>,
    ): Index! {
        const ename = _.export_name ?? return _.idx;
        if (out.buf.len == 0) out.alloc = alloc;
        const alias_id = gensym.gen(span);
        let al = Alias.init(span);
        al.id = alias_id;
        al.target_kind = AliasTargetKind.CoreExport;
        al.instance_idx = _.idx;
        al.export_name = ename;
        al.sort = _.kind;

        let f = ComponentField.empty(ComponentFieldKind.Alias);
        f.alias = al;
        try out.push(f);
        return Index.fromId(alias_id);
    }
}

/// Parses a `CoreItemRef`: `(core func|table|memory|global $idx ["export_name"])`.
pub fn parseCoreItemRef(p: *Parser): CoreItemRef! {
    let sub = try p.enterParens();
    const sort = try parseComponentSort(&sub);
    const idx = try sub.parseIndex();
    let ename: ([]const u8)? = null;
    if (!sub.isEmpty()) {
        ename = try sub.parseString();
    }
    try sub.expectEmpty();
    return CoreItemRef.init(sort, idx, ename);
}

/// Summary statistics for a parsed Component Model `Component`.
pub struct ComponentSummary {
    pub core_modules: usize,
    pub core_instances: usize,
    pub core_types: usize,
    pub comp_types: usize,
    pub canons: usize,
    pub aliases: usize,
    pub instances: usize,
    pub imports: usize,
    pub exports: usize,
    pub custom_sections: usize,

    pub static fn fromComponent(comp: *const Component): ComponentSummary {
        let s = ComponentSummary {
            core_modules: 0,
            core_instances: 0,
            core_types: 0,
            comp_types: 0,
            canons: 0,
            aliases: 0,
            instances: 0,
            imports: 0,
            exports: 0,
            custom_sections: 0,
        };
        if (comp.kind == ComponentKind.Binary) return s;
        for (f of comp.fields.items) {
            switch (f.kind) {
                ComponentFieldKind.CoreModule => s.core_modules += 1,
                ComponentFieldKind.CoreInstance => s.core_instances += 1,
                ComponentFieldKind.CoreType => s.core_types += 1,
                ComponentFieldKind.Type => s.comp_types += 1,
                ComponentFieldKind.Canon => s.canons += 1,
                ComponentFieldKind.Alias => s.aliases += 1,
                ComponentFieldKind.Instance => s.instances += 1,
                ComponentFieldKind.Import => s.imports += 1,
                ComponentFieldKind.Export => s.exports += 1,
                ComponentFieldKind.Custom => s.custom_sections += 1,
                else => {},
            }
        }
        return s;
    }

    pub fn totalFields(): usize {
        return _.core_modules
            + _.core_instances
            + _.core_types
            + _.comp_types
            + _.canons
            + _.aliases
            + _.instances
            + _.imports
            + _.exports
            + _.custom_sections;
    }
}
