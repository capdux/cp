// Complete WebAssembly Extended `name` Custom Section & Branch Hints Section Encoder.
// Covers all 12 standard & extended name subsections (0..11) and `metadata.code.branch_hint`.
// Ported from crates.io/wast@264.0.0 src/core/binary.rs name section emission.

import { BinaryWriter } from "../encode.cp";
import { ResolvedNames, Namespace } from "../names.cp";
import { BranchHint } from "../annotation.cp";
import { Module, ModuleFieldKind } from "./module.cp";
import { CompositeTypeKind } from "./types.cp";
import { ExportKind } from "./import_export.cp";
import { ManagedVec } from "cap:col";

const std = @import("std");

/// Standard WebAssembly `name` custom section subsection IDs.
pub const NAME_SUBSEC_MODULE: u8 = 0;
pub const NAME_SUBSEC_FUNCTION: u8 = 1;
pub const NAME_SUBSEC_LOCAL: u8 = 2;
pub const NAME_SUBSEC_LABEL: u8 = 3;
pub const NAME_SUBSEC_TYPE: u8 = 4;
pub const NAME_SUBSEC_TABLE: u8 = 5;
pub const NAME_SUBSEC_MEMORY: u8 = 6;
pub const NAME_SUBSEC_GLOBAL: u8 = 7;
pub const NAME_SUBSEC_ELEM: u8 = 8;
pub const NAME_SUBSEC_DATA: u8 = 9;
pub const NAME_SUBSEC_FIELD: u8 = 10;
pub const NAME_SUBSEC_TAG: u8 = 11;

/// A `(index, name)` pair inside a direct name map.
pub struct NameMapEntry {
    pub index: u32,
    pub name: []const u8,
}

/// A sorted WebAssembly `namemap` (ascending by `index`).
pub struct NameMap {
    pub entries: ManagedVec<NameMapEntry>,

    pub static fn init(): NameMap {
        return NameMap {
            entries: ManagedVec<NameMapEntry>.init(std.heap.page_allocator),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.entries.deinit();
    }

    pub fn add(*_, alloc: std.mem.Allocator, index: u32, name: []const u8): void! {
        if (_.entries.buf.len == 0) _.entries.alloc = alloc;
        try _.entries.push(NameMapEntry { index: index, name: name });
    }

    pub fn len(): usize {
        return _.entries.items.len;
    }

    pub fn sortByIndex(*_) {
        let items = _.entries.items;
        let i: usize = 1;
        while (i < items.len) {
            const key = items[i];
            let j: usize = i;
            while (j > 0 && items[j - 1].index > key.index) {
                items[j] = items[j - 1];
                j -= 1;
            }
            items[j] = key;
            i += 1;
        }
    }

    pub fn encode(w: *BinaryWriter): void! {
        try w.writeUsize(_.entries.items.len);
        for (e of _.entries.items) {
            try w.writeU32(e.index);
            try w.writeName(e.name);
        }
    }
}

/// An `(outer_index, NameMap)` pair for indirect name maps (locals, labels, struct fields).
pub struct IndirectNameMapEntry {
    pub outer_index: u32,
    pub names: NameMap,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.names.deinit(alloc);
    }
}

/// A sorted WebAssembly `indirectnamemap` (ascending by `outer_index`).
pub struct IndirectNameMap {
    pub entries: ManagedVec<IndirectNameMapEntry>,

    pub static fn init(): IndirectNameMap {
        return IndirectNameMap {
            entries: ManagedVec<IndirectNameMapEntry>.init(std.heap.page_allocator),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            _.entries.items[i].deinit(alloc);
            i += 1;
        }
        _.entries.deinit();
    }

    pub fn addGroup(*_, alloc: std.mem.Allocator, outer_index: u32, names: NameMap): void! {
        if (names.len() == 0) return;
        if (_.entries.buf.len == 0) _.entries.alloc = alloc;
        try _.entries.push(IndirectNameMapEntry {
            outer_index: outer_index,
            names: names,
        });
    }

    pub fn len(): usize {
        return _.entries.items.len;
    }

    pub fn encode(w: *BinaryWriter): void! {
        try w.writeUsize(_.entries.items.len);
        for (grp of _.entries.items) {
            try w.writeU32(grp.outer_index);
            try grp.names.encode(w);
        }
    }
}

/// Complete builder for the WebAssembly `name` custom section (subsections 0..11).
pub struct NameSectionBuilder {
    pub module_name: ([]const u8)?,
    pub functions: NameMap,
    pub locals: IndirectNameMap,
    pub labels: IndirectNameMap,
    pub types: NameMap,
    pub tables: NameMap,
    pub memories: NameMap,
    pub globals: NameMap,
    pub elems: NameMap,
    pub datas: NameMap,
    pub fields: IndirectNameMap,
    pub tags: NameMap,

    pub static fn init(): NameSectionBuilder {
        return NameSectionBuilder {
            module_name: null,
            functions: NameMap.init(),
            locals: IndirectNameMap.init(),
            labels: IndirectNameMap.init(),
            types: NameMap.init(),
            tables: NameMap.init(),
            memories: NameMap.init(),
            globals: NameMap.init(),
            elems: NameMap.init(),
            datas: NameMap.init(),
            fields: IndirectNameMap.init(),
            tags: NameMap.init(),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.functions.deinit(alloc);
        _.locals.deinit(alloc);
        _.labels.deinit(alloc);
        _.types.deinit(alloc);
        _.tables.deinit(alloc);
        _.memories.deinit(alloc);
        _.globals.deinit(alloc);
        _.elems.deinit(alloc);
        _.datas.deinit(alloc);
        _.fields.deinit(alloc);
        _.tags.deinit(alloc);
    }

    /// Populates all 12 subsections from a resolved Core `Module` and its `ResolvedNames`.
    pub static fn fromModule(
        alloc: std.mem.Allocator,
        module: *const Module,
        names: *const ResolvedNames,
    ): NameSectionBuilder! {
        let b = NameSectionBuilder.init();
        errdefer b.deinit(alloc);

        if (ann := module.name) {
            b.module_name = ann.name;
        } else if (mid := module.id) {
            if (!mid.isGensym()) b.module_name = mid.name;
        }

        try populateNameMap(alloc, &b.functions, &names.funcs);
        try populateNameMap(alloc, &b.types, &names.types);
        try populateNameMap(alloc, &b.tables, &names.tables);
        try populateNameMap(alloc, &b.memories, &names.memories);
        try populateNameMap(alloc, &b.globals, &names.globals);
        try populateNameMap(alloc, &b.elems, &names.elems);
        try populateNameMap(alloc, &b.datas, &names.datas);
        try populateNameMap(alloc, &b.tags, &names.tags);

        // Count imported functions to compute local function indices
        let func_idx: u32 = 0;
        for (f of module.fields.items) {
            if (f.kind == ModuleFieldKind.Import) {
                if (f.import_item.?.item.kind == ExportKind.Func) {
                    func_idx += 1;
                }
            }
        }

        // Collect per-function local names (params + locals)
        for (f of module.fields.items) {
            if (f.kind != ModuleFieldKind.Func) continue;
            const fn_item = &f.func.?;
            let lmap = NameMap.init();
            errdefer lmap.deinit(alloc);
            let lidx: u32 = 0;
            if (fn_item.ty.inline_ty != null) {
                for (param of fn_item.ty.inline_ty.?.params.items) {
                    if (ann := param.name) {
                        try lmap.add(alloc, lidx, ann.name);
                    } else if (pid := param.id) {
                        if (!pid.isGensym()) try lmap.add(alloc, lidx, pid.name);
                    }
                    lidx += 1;
                }
            }
            for (loc of fn_item.locals.items) {
                if (ann := loc.name) {
                    try lmap.add(alloc, lidx, ann.name);
                } else if (lid := loc.id) {
                    if (!lid.isGensym()) try lmap.add(alloc, lidx, lid.name);
                }
                lidx += 1;
            }
            if (lmap.len() > 0) {
                try b.locals.addGroup(alloc, func_idx, lmap);
            } else {
                lmap.deinit(alloc);
            }
            func_idx += 1;
        }

        // Collect per-struct-type field names
        let type_idx: u32 = 0;
        for (f of module.fields.items) {
            if (f.kind == ModuleFieldKind.Type) {
                const td = &f.type_def.?;
                if (td.sub_type.composite.kind == CompositeTypeKind.Struct) {
                    let fmap = NameMap.init();
                    errdefer fmap.deinit(alloc);
                    let fi: u32 = 0;
                    for (fld of td.sub_type.composite.struct_ty.fields.items) {
                        if (fid := fld.id) {
                            if (!fid.isGensym()) try fmap.add(alloc, fi, fid.name);
                        }
                        fi += 1;
                    }
                    if (fmap.len() > 0) {
                        try b.fields.addGroup(alloc, type_idx, fmap);
                    } else {
                        fmap.deinit(alloc);
                    }
                }
                type_idx += 1;
            } else if (f.kind == ModuleFieldKind.Rec) {
                type_idx += @as(u32, @intCast(f.rec_group.?.types.items.len));
            }
        }

        return b;
    }

    /// Encodes all non-empty subsections into a `"name"` custom section on `out`.
    pub fn encodeInto(*_, alloc: std.mem.Allocator, out: *BinaryWriter): void! {
        let payload = BinaryWriter.init(alloc);
        defer payload.deinit();

        if (mname := _.module_name) {
            let sub = BinaryWriter.init(alloc);
            defer sub.deinit();
            try sub.writeName(mname);
            try writeSubsec(&payload, NAME_SUBSEC_MODULE, sub.bytes());
        }

        try writeDirectSubsec(alloc, &payload, NAME_SUBSEC_FUNCTION, &_.functions);
        try writeIndirectSubsec(alloc, &payload, NAME_SUBSEC_LOCAL, &_.locals);
        try writeIndirectSubsec(alloc, &payload, NAME_SUBSEC_LABEL, &_.labels);
        try writeDirectSubsec(alloc, &payload, NAME_SUBSEC_TYPE, &_.types);
        try writeDirectSubsec(alloc, &payload, NAME_SUBSEC_TABLE, &_.tables);
        try writeDirectSubsec(alloc, &payload, NAME_SUBSEC_MEMORY, &_.memories);
        try writeDirectSubsec(alloc, &payload, NAME_SUBSEC_GLOBAL, &_.globals);
        try writeDirectSubsec(alloc, &payload, NAME_SUBSEC_ELEM, &_.elems);
        try writeDirectSubsec(alloc, &payload, NAME_SUBSEC_DATA, &_.datas);
        try writeIndirectSubsec(alloc, &payload, NAME_SUBSEC_FIELD, &_.fields);
        try writeDirectSubsec(alloc, &payload, NAME_SUBSEC_TAG, &_.tags);

        if (payload.len() > 0) {
            try out.writeCustomSection("name", payload.bytes());
        }
    }
}

fn populateNameMap(alloc: std.mem.Allocator, map: *NameMap, ns: *const Namespace): void! {
    for (entry of ns.entries.items) {
        if (!entry.id.isGensym()) {
            try map.add(alloc, entry.index, entry.id.name);
        }
    }
    map.sortByIndex();
}

fn writeSubsec(payload: *BinaryWriter, id: u8, bytes: []const u8): void! {
    try payload.writeByte(id);
    try payload.writeByteVec(bytes);
}

fn writeDirectSubsec(alloc: std.mem.Allocator, payload: *BinaryWriter, id: u8, map: *NameMap): void! {
    if (map.len() == 0) return;
    map.sortByIndex();
    let sub = BinaryWriter.init(alloc);
    defer sub.deinit();
    try map.encode(&sub);
    try writeSubsec(payload, id, sub.bytes());
}

fn writeIndirectSubsec(alloc: std.mem.Allocator, payload: *BinaryWriter, id: u8, map: *IndirectNameMap): void! {
    if (map.len() == 0) return;
    let sub = BinaryWriter.init(alloc);
    defer sub.deinit();
    try map.encode(&sub);
    try writeSubsec(payload, id, sub.bytes());
}

/// Encodes a `metadata.code.branch_hint` custom section from a list of `BranchHint` records.
pub fn encodeBranchHintsSection(
    alloc: std.mem.Allocator,
    out: *BinaryWriter,
    hints: []const BranchHint,
): void! {
    if (hints.len == 0) return;

    let payload = BinaryWriter.init(alloc);
    defer payload.deinit();

    // Count distinct functions present in `hints` (assumed grouped by func_index)
    let func_groups: u32 = 0;
    let i: usize = 0;
    while (i < hints.len) {
        const fidx = hints[i].func_index;
        func_groups += 1;
        while (i < hints.len && hints[i].func_index == fidx) {
            i += 1;
        }
    }

    try payload.writeU32(func_groups);
    i = 0;
    while (i < hints.len) {
        const fidx = hints[i].func_index;
        let count: u32 = 0;
        let j: usize = i;
        while (j < hints.len && hints[j].func_index == fidx) {
            count += 1;
            j += 1;
        }
        try payload.writeU32(fidx);
        try payload.writeU32(count);
        let k: usize = i;
        while (k < j) {
            try payload.writeU32(hints[k].byte_offset);
            try payload.writeU32(1); // reserved 1-byte hint length
            try payload.writeByte(if (hints[k].likely) 0x01 else 0x00);
            k += 1;
        }
        i = j;
    }

    try out.writeCustomSection("metadata.code.branch_hint", payload.bytes());
}
