// Namespace index tables, deterministic gensym, and symbol resolution maps.
// Ported from crates.io/wast@264.0.0 src/names.rs and src/gensym.rs.

import { Span } from "./error.cp";
import { Id, Index, IndexKind } from "./token.cp";
import { ManagedVec } from "cap:col";

const std = @import("std");

/// Deterministic symbol generator for synthesized identifiers during WAT expansion.
pub struct Gensym {
    pub next_gen: u32,

    pub static fn init(): Gensym {
        return Gensym { next_gen: 1 };
    }

    pub fn reset(*_) {
        _.next_gen = 1;
    }

    /// Generates a fresh unique `Id` with a non-zero generation counter.
    pub fn gen(*_, span: Span): Id {
        const g = _.next_gen;
        _.next_gen += 1;
        return Id.gensym(span, g);
    }

    /// Fills `slot` with a generated `Id` if it is currently null, returning the resulting `Id`.
    pub fn fill(*_, span: Span, slot: *(Id?)): Id {
        if (existing := slot.*) {
            return existing;
        }
        const created = _.gen(span);
        slot.* = created;
        return created;
    }
}

/// An entry in a `Namespace`, mapping an `Id` to its numeric index.
pub struct NamespaceEntry {
    pub id: Id,
    pub index: u32,
}

/// A WebAssembly index space mapping symbolic `$id`s to dense 0-based `u32` indices.
/// Mirrors `wast::names::Namespace`.
pub struct Namespace {
    pub entries: ManagedVec<NamespaceEntry>,
    pub count: u32,
    pub desc: []const u8,

    pub static fn init(desc: []const u8): Namespace {
        return Namespace {
            entries: ManagedVec<NamespaceEntry>.init(std.heap.page_allocator),
            count: 0,
            desc: desc,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.entries.deinit();
    }

    pub fn clear(*_) {
        _.entries.clearRetainingCapacity();
        _.count = 0;
    }

    /// Registers an optional identifier at the next sequential index, returning that index.
    /// Returns `error.DuplicateName` if the same non-gensym `Id` is already registered.
    pub fn register(*_, alloc: std.mem.Allocator, name: Id?): u32! {
        const idx = _.count;
        _.count += 1;
        if (id := name) {
            if (_.lookup(id) != null) {
                return error.DuplicateName;
            }
            if (_.entries.buf.len == 0) _.entries.alloc = alloc;
            try _.entries.push(NamespaceEntry { id: id, index: idx });
        }
        return idx;
    }

    /// Registers an identifier at a specific index (used for aliases or explicit slots).
    pub fn registerAt(*_, alloc: std.mem.Allocator, id: Id, idx: u32): void! {
        if (_.lookup(id) != null) {
            return error.DuplicateName;
        }
        if (_.entries.buf.len == 0) _.entries.alloc = alloc;
        try _.entries.push(NamespaceEntry { id: id, index: idx });
        if (idx >= _.count) {
            _.count = idx + 1;
        }
    }

    /// Registers an identifier specifically for a given `Id`, returning the assigned index.
    pub fn registerSpecific(*_, alloc: std.mem.Allocator, id: Id): u32! {
        return _.register(alloc, id);
    }

    /// Looks up the numeric index for `id`, or `null` if not found.
    pub fn lookup(id: Id): u32? {
        for (entry of _.entries.items) {
            if (entry.id.eql(id)) {
                return entry.index;
            }
        }
        return null;
    }

    /// Looks up the numeric index for a raw name string (generation 0), or `null`.
    pub fn lookupName(name: []const u8): u32? {
        for (entry of _.entries.items) {
            if (entry.id.generation == 0 && std.mem.eql(u8, entry.id.name, name)) {
                return entry.index;
            }
        }
        return null;
    }

    /// Resolves an `Index` in place: if symbolic (`IndexKind.Id`), replaces it with `IndexKind.Num`.
    pub fn resolve(idx: *Index): u32! {
        if (idx.kind == IndexKind.Num) {
            return idx.num;
        }
        if (found := _.lookup(idx.id)) {
            idx.resolveTo(found);
            return found;
        }
        return error.UnknownName;
    }

    /// Returns the total number of items registered in this namespace.
    pub fn len(): u32 {
        return _.count;
    }

    /// Returns the name associated with a numeric index, if any.
    pub fn nameOf(idx: u32): ([]const u8)? {
        for (entry of _.entries.items) {
            if (entry.index == idx && !entry.id.isGensym()) {
                return entry.id.name;
            }
        }
        return null;
    }
}

/// A stack of block/loop/if labels for resolving branch target indices inside a function body.
/// Labels are resolved innermost-first (relative depth 0 = innermost enclosing block).
pub struct LabelStack {
    pub labels: ManagedVec<Id?>,

    pub static fn init(): LabelStack {
        return LabelStack {
            labels: ManagedVec<Id?>.init(std.heap.page_allocator),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.labels.deinit();
    }

    pub fn clear(*_) {
        _.labels.clearRetainingCapacity();
    }

    pub fn push(*_, alloc: std.mem.Allocator, label: Id?): void! {
        if (_.labels.buf.len == 0) _.labels.alloc = alloc;
        try _.labels.push(label);
    }

    pub fn pop(*_) {
        if (_.labels.items.len > 0) {
            * = _.labels.pop();
        }
    }

    pub fn depth(): usize {
        return _.labels.items.len;
    }

    /// Resolves a branch label `Index` to a relative depth (0 = innermost).
    pub fn resolve(idx: *Index): u32! {
        if (idx.kind == IndexKind.Num) {
            return idx.num;
        }
        let i: usize = _.labels.items.len;
        let rel_depth: u32 = 0;
        while (i > 0) {
            i -= 1;
            if (lbl := _.labels.items[i]) {
                if (lbl.eql(idx.id)) {
                    idx.resolveTo(rel_depth);
                    return rel_depth;
                }
            }
            rel_depth += 1;
        }
        return error.UnknownName;
    }
}

/// Resolved name lookup table returned by `Module.resolve()`.
pub struct ResolvedNames {
    pub types: Namespace,
    pub funcs: Namespace,
    pub tables: Namespace,
    pub memories: Namespace,
    pub globals: Namespace,
    pub tags: Namespace,
    pub elems: Namespace,
    pub datas: Namespace,

    pub static fn init(): ResolvedNames {
        return ResolvedNames {
            types: Namespace.init("type"),
            funcs: Namespace.init("func"),
            tables: Namespace.init("table"),
            memories: Namespace.init("memory"),
            globals: Namespace.init("global"),
            tags: Namespace.init("tag"),
            elems: Namespace.init("elem"),
            datas: Namespace.init("data"),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.types.deinit(alloc);
        _.funcs.deinit(alloc);
        _.tables.deinit(alloc);
        _.memories.deinit(alloc);
        _.globals.deinit(alloc);
        _.tags.deinit(alloc);
        _.elems.deinit(alloc);
        _.datas.deinit(alloc);
    }

    pub fn lookupFunc(name: []const u8): u32? {
        return _.funcs.lookupName(name);
    }

    pub fn lookupType(name: []const u8): u32? {
        return _.types.lookupName(name);
    }

    pub fn lookupMemory(name: []const u8): u32? {
        return _.memories.lookupName(name);
    }

    pub fn lookupTable(name: []const u8): u32? {
        return _.tables.lookupName(name);
    }

    pub fn lookupGlobal(name: []const u8): u32? {
        return _.globals.lookupName(name);
    }

    pub fn lookupTag(name: []const u8): u32? {
        return _.tags.lookupName(name);
    }
}
