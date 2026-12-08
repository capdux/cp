// WebAssembly Core & GC types, limits, memargs, name tables, and WAT type formatters.
// Ported from crates.io/wasmprinter@0.264.0 src/lib.rs.

import { BinaryReader } from "./reader.cp";
import { PrintBuffer } from "./print.cp";

const std = @import("std");

/// Core WebAssembly section IDs.
pub const SEC_CUSTOM: u8 = 0;
pub const SEC_TYPE: u8 = 1;
pub const SEC_IMPORT: u8 = 2;
pub const SEC_FUNCTION: u8 = 3;
pub const SEC_TABLE: u8 = 4;
pub const SEC_MEMORY: u8 = 5;
pub const SEC_GLOBAL: u8 = 6;
pub const SEC_EXPORT: u8 = 7;
pub const SEC_START: u8 = 8;
pub const SEC_ELEMENT: u8 = 9;
pub const SEC_CODE: u8 = 10;
pub const SEC_DATA: u8 = 11;
pub const SEC_DATA_COUNT: u8 = 12;
pub const SEC_TAG: u8 = 13;

/// External import/export kind bytes.
pub const EXTERN_FUNC: u8 = 0x00;
pub const EXTERN_TABLE: u8 = 0x01;
pub const EXTERN_MEMORY: u8 = 0x02;
pub const EXTERN_GLOBAL: u8 = 0x03;
pub const EXTERN_TAG: u8 = 0x04;

/// Abstract heap type discriminant for GC / reference types.
pub enum HeapTypeKind {
    Func,
    Extern,
    Any,
    Eq,
    I31,
    Struct,
    Array,
    NoFunc,
    NoExtern,
    None,
    Exn,
    NoExn,
    Concrete,
}

pub struct HeapType {
    pub kind: HeapTypeKind,
    pub index: u32,

    pub static fn abstract(kind: HeapTypeKind): HeapType {
        return HeapType { kind: kind, index: 0 };
    }

    pub static fn concrete(index: u32): HeapType {
        return HeapType { kind: HeapTypeKind.Concrete, index: index };
    }

    pub fn print(p: *PrintBuffer): !void {
        switch (_.kind) {
            HeapTypeKind.Func => try p.writeType("func"),
            HeapTypeKind.Extern => try p.writeType("extern"),
            HeapTypeKind.Any => try p.writeType("any"),
            HeapTypeKind.Eq => try p.writeType("eq"),
            HeapTypeKind.I31 => try p.writeType("i31"),
            HeapTypeKind.Struct => try p.writeType("struct"),
            HeapTypeKind.Array => try p.writeType("array"),
            HeapTypeKind.NoFunc => try p.writeType("nofunc"),
            HeapTypeKind.NoExtern => try p.writeType("noextern"),
            HeapTypeKind.None => try p.writeType("none"),
            HeapTypeKind.Exn => try p.writeType("exn"),
            HeapTypeKind.NoExn => try p.writeType("noexn"),
            HeapTypeKind.Concrete => try p.writeU32(_.index),
        }
    }
}

/// Value type discriminant covering MVP, SIMD, Reference Types, and GC.
pub enum ValTypeKind {
    I32,
    I64,
    F32,
    F64,
    V128,
    Ref,
}

pub struct ValType {
    pub kind: ValTypeKind,
    pub nullable: bool,
    pub heap_type: HeapType,

    pub static fn simple(kind: ValTypeKind): ValType {
        return ValType { kind: kind, nullable: true, heap_type: HeapType.abstract(HeapTypeKind.Func) };
    }

    pub static fn refType(nullable: bool, ht: HeapType): ValType {
        return ValType { kind: ValTypeKind.Ref, nullable: nullable, heap_type: ht };
    }

    pub fn print(p: *PrintBuffer): !void {
        switch (_.kind) {
            ValTypeKind.I32 => try p.writeType("i32"),
            ValTypeKind.I64 => try p.writeType("i64"),
            ValTypeKind.F32 => try p.writeType("f32"),
            ValTypeKind.F64 => try p.writeType("f64"),
            ValTypeKind.V128 => try p.writeType("v128"),
            ValTypeKind.Ref => {
                if (_.nullable) {
                    switch (_.heap_type.kind) {
                        HeapTypeKind.Func => { try p.writeType("funcref"); return; },
                        HeapTypeKind.Extern => { try p.writeType("externref"); return; },
                        HeapTypeKind.Any => { try p.writeType("anyref"); return; },
                        HeapTypeKind.Eq => { try p.writeType("eqref"); return; },
                        HeapTypeKind.I31 => { try p.writeType("i31ref"); return; },
                        HeapTypeKind.Struct => { try p.writeType("structref"); return; },
                        HeapTypeKind.Array => { try p.writeType("arrayref"); return; },
                        HeapTypeKind.Exn => { try p.writeType("exnref"); return; },
                        else => {},
                    }
                }
                try p.writeStr("(");
                try p.writeType("ref");
                if (_.nullable) {
                    try p.writeSpace();
                    try p.writeType("null");
                }
                try p.writeSpace();
                try _.heap_type.print(p);
                try p.writeStr(")");
            },
        }
    }
}

/// Decode a WebAssembly heap type from `r`.
pub fn readHeapType(r: *BinaryReader): !HeapType {
    const first = try r.peekByte();
    if ((first & 0x80) == 0 and first >= 0x60) {
        * = try r.readByte();
        switch (first) {
            0x70 => return HeapType.abstract(HeapTypeKind.Func),
            0x6f => return HeapType.abstract(HeapTypeKind.Extern),
            0x6e => return HeapType.abstract(HeapTypeKind.Any),
            0x6d => return HeapType.abstract(HeapTypeKind.Eq),
            0x6c => return HeapType.abstract(HeapTypeKind.I31),
            0x6b => return HeapType.abstract(HeapTypeKind.Struct),
            0x6a => return HeapType.abstract(HeapTypeKind.Array),
            0x73 => return HeapType.abstract(HeapTypeKind.NoFunc),
            0x72 => return HeapType.abstract(HeapTypeKind.NoExtern),
            0x71 => return HeapType.abstract(HeapTypeKind.None),
            0x69 => return HeapType.abstract(HeapTypeKind.Exn),
            0x74 => return HeapType.abstract(HeapTypeKind.NoExn),
            else => return error.InvalidHeapType,
        }
    }
    const idx = try r.readVarI33();
    if (idx < 0) return error.InvalidHeapType;
    return HeapType.concrete(@intCast(idx));
}

/// Decode a WebAssembly value type from `r`.
pub fn readValType(r: *BinaryReader): !ValType {
    const b = try r.readByte();
    switch (b) {
        0x7f => return ValType.simple(ValTypeKind.I32),
        0x7e => return ValType.simple(ValTypeKind.I64),
        0x7d => return ValType.simple(ValTypeKind.F32),
        0x7c => return ValType.simple(ValTypeKind.F64),
        0x7b => return ValType.simple(ValTypeKind.V128),
        0x70 => return ValType.refType(true, HeapType.abstract(HeapTypeKind.Func)),
        0x6f => return ValType.refType(true, HeapType.abstract(HeapTypeKind.Extern)),
        0x6e => return ValType.refType(true, HeapType.abstract(HeapTypeKind.Any)),
        0x6d => return ValType.refType(true, HeapType.abstract(HeapTypeKind.Eq)),
        0x6c => return ValType.refType(true, HeapType.abstract(HeapTypeKind.I31)),
        0x6b => return ValType.refType(true, HeapType.abstract(HeapTypeKind.Struct)),
        0x6a => return ValType.refType(true, HeapType.abstract(HeapTypeKind.Array)),
        0x69 => return ValType.refType(true, HeapType.abstract(HeapTypeKind.Exn)),
        0x63 => {
            const ht = try readHeapType(r);
            return ValType.refType(true, ht);
        },
        0x64 => {
            const ht = try readHeapType(r);
            return ValType.refType(false, ht);
        },
        else => return error.InvalidValType,
    }
}

/// Block type for `block`, `loop`, `if`, `try_table`.
pub enum BlockTypeKind {
    Empty,
    Value,
    TypeIndex,
}

pub struct BlockType {
    pub kind: BlockTypeKind,
    pub val_type: ValType,
    pub type_idx: u32,

    pub static fn read(r: *BinaryReader): !BlockType {
        const b = try r.peekByte();
        if (b == 0x40) {
            * = try r.readByte();
            return BlockType { kind: BlockTypeKind.Empty, val_type: ValType.simple(ValTypeKind.I32), type_idx: 0 };
        }
        if (b >= 0x63 and b <= 0x7f) {
            const vt = try readValType(r);
            return BlockType { kind: BlockTypeKind.Value, val_type: vt, type_idx: 0 };
        }
        const idx = try r.readVarI33();
        if (idx < 0) return error.InvalidBlockType;
        return BlockType { kind: BlockTypeKind.TypeIndex, val_type: ValType.simple(ValTypeKind.I32), type_idx: @intCast(idx) };
    }

    pub fn print(p: *PrintBuffer): !void {
        switch (_.kind) {
            BlockTypeKind.Empty => {},
            BlockTypeKind.Value => {
                try p.writeStr(" (");
                try p.writeKeyword("result");
                try p.writeSpace();
                try _.val_type.print(p);
                try p.writeStr(")");
            },
            BlockTypeKind.TypeIndex => {
                try p.writeStr(" (");
                try p.writeKeyword("type");
                try p.writeSpace();
                try p.writeU32(_.type_idx);
                try p.writeStr(")");
            },
        }
    }
}

/// Memory / table limits (supports memory64 and shared memories).
pub struct Limits {
    pub initial: u64,
    pub maximum: u64?,
    pub is_memory64: bool,
    pub is_shared: bool,

    pub static fn read(r: *BinaryReader): !Limits {
        const flags = try r.readByte();
        const has_max = (flags & 0x01) != 0;
        const is_shared = (flags & 0x02) != 0;
        const is_mem64 = (flags & 0x04) != 0;
        const initial: u64 = if (is_mem64) try r.readVarU64() else @as(u64, try r.readVarU32());
        let maximum: u64? = null;
        if (has_max) {
            maximum = if (is_mem64) try r.readVarU64() else @as(u64, try r.readVarU32());
        }
        return Limits {
            initial: initial,
            maximum: maximum,
            is_memory64: is_mem64,
            is_shared: is_shared,
        };
    }

    pub fn print(p: *PrintBuffer): !void {
        if (_.is_memory64) {
            try p.writeType("i64");
            try p.writeSpace();
        }
        try p.writeU64(_.initial);
        if (m := _.maximum) {
            try p.writeSpace();
            try p.writeU64(m);
        }
        if (_.is_shared) {
            try p.writeSpace();
            try p.writeKeyword("shared");
        }
    }
}

/// Memory immediate `(align, offset, memory_index)` for load/store instructions.
pub struct MemArg {
    pub align_log2: u32,
    pub offset: u64,
    pub memory: u32,

    pub static fn read(r: *BinaryReader): !MemArg {
        const raw_align = try r.readVarU32();
        let memory: u32 = 0;
        let align_log2 = raw_align;
        if ((raw_align & 0x40) != 0) {
            align_log2 = raw_align & 0x3f;
            memory = try r.readVarU32();
        }
        const offset = try r.readVarU64();
        return MemArg { align_log2: align_log2, offset: offset, memory: memory };
    }

    pub fn print(p: *PrintBuffer, natural_align_log2: u32): !void {
        if (_.memory != 0) {
            try p.writeSpace();
            try p.writeU32(_.memory);
        }
        if (_.offset != 0) {
            try p.writeStr(" offset=");
            try p.writeU64(_.offset);
        }
        if (_.align_log2 != natural_align_log2) {
            const align_bytes: u32 = @as(u32, 1) << @as(u5, @intCast(@min(_.align_log2, 31)));
            try p.writeStr(" align=");
            try p.writeU32(align_bytes);
        }
    }
}

/// Table type (`elem_type`, `limits`).
pub struct TableType {
    pub elem_type: ValType,
    pub limits: Limits,

    pub static fn read(r: *BinaryReader): !TableType {
        const et = try readValType(r);
        const lim = try Limits.read(r);
        return TableType { elem_type: et, limits: lim };
    }

    pub fn print(p: *PrintBuffer): !void {
        try _.limits.print(p);
        try p.writeSpace();
        try _.elem_type.print(p);
    }
}

/// Global type (`val_type`, `mutable`).
pub struct GlobalType {
    pub val_type: ValType,
    pub mutable: bool,

    pub static fn read(r: *BinaryReader): !GlobalType {
        const vt = try readValType(r);
        const mut_b = try r.readByte();
        if (mut_b > 1) return error.InvalidGlobalMutability;
        return GlobalType { val_type: vt, mutable: mut_b == 1 };
    }

    pub fn print(p: *PrintBuffer): !void {
        if (_.mutable) {
            try p.writeStr("(");
            try p.writeKeyword("mut");
            try p.writeSpace();
            try _.val_type.print(p);
            try p.writeStr(")");
        } else {
            try _.val_type.print(p);
        }
    }
}

/// Index -> name entry from the custom `name` section.
pub struct NameEntry {
    pub index: u32,
    pub name: []const u8,
}

/// Indirect `(parent_idx, child_idx) -> name` entry (e.g. function locals or labels).
pub struct IndirectNameEntry {
    pub parent_index: u32,
    pub child_index: u32,
    pub name: []const u8,
}

/// Parsed custom `name` section tables for symbolic WAT printing.
pub struct ModuleNames {
    pub allocator: std.mem.Allocator,
    pub module_name: ([]const u8)?,
    pub func_names: std.ArrayListUnmanaged(NameEntry),
    pub local_names: std.ArrayListUnmanaged(IndirectNameEntry),
    pub label_names: std.ArrayListUnmanaged(IndirectNameEntry),
    pub type_names: std.ArrayListUnmanaged(NameEntry),
    pub table_names: std.ArrayListUnmanaged(NameEntry),
    pub memory_names: std.ArrayListUnmanaged(NameEntry),
    pub global_names: std.ArrayListUnmanaged(NameEntry),
    pub elem_names: std.ArrayListUnmanaged(NameEntry),
    pub data_names: std.ArrayListUnmanaged(NameEntry),
    pub tag_names: std.ArrayListUnmanaged(NameEntry),

    pub static fn init(allocator: std.mem.Allocator): ModuleNames {
        return ModuleNames {
            allocator: allocator,
            module_name: null,
            func_names: std.ArrayListUnmanaged(NameEntry).empty,
            local_names: std.ArrayListUnmanaged(IndirectNameEntry).empty,
            label_names: std.ArrayListUnmanaged(IndirectNameEntry).empty,
            type_names: std.ArrayListUnmanaged(NameEntry).empty,
            table_names: std.ArrayListUnmanaged(NameEntry).empty,
            memory_names: std.ArrayListUnmanaged(NameEntry).empty,
            global_names: std.ArrayListUnmanaged(NameEntry).empty,
            elem_names: std.ArrayListUnmanaged(NameEntry).empty,
            data_names: std.ArrayListUnmanaged(NameEntry).empty,
            tag_names: std.ArrayListUnmanaged(NameEntry).empty,
        };
    }

    pub fn deinit(*_) {
        _.func_names.deinit(_.allocator);
        _.local_names.deinit(_.allocator);
        _.label_names.deinit(_.allocator);
        _.type_names.deinit(_.allocator);
        _.table_names.deinit(_.allocator);
        _.memory_names.deinit(_.allocator);
        _.global_names.deinit(_.allocator);
        _.elem_names.deinit(_.allocator);
        _.data_names.deinit(_.allocator);
        _.tag_names.deinit(_.allocator);
    }

    static fn findDirect(list: []const NameEntry, idx: u32): ([]const u8)? {
        for (e of list) {
            if (e.index == idx) return e.name;
        }
        return null;
    }

    static fn findIndirect(list: []const IndirectNameEntry, parent: u32, child: u32): ([]const u8)? {
        for (e of list) {
            if (e.parent_index == parent and e.child_index == child) return e.name;
        }
        return null;
    }

    pub fn funcName(idx: u32): ([]const u8)? { return ModuleNames.findDirect(_.func_names.items, idx); }
    pub fn typeName(idx: u32): ([]const u8)? { return ModuleNames.findDirect(_.type_names.items, idx); }
    pub fn tableName(idx: u32): ([]const u8)? { return ModuleNames.findDirect(_.table_names.items, idx); }
    pub fn memoryName(idx: u32): ([]const u8)? { return ModuleNames.findDirect(_.memory_names.items, idx); }
    pub fn globalName(idx: u32): ([]const u8)? { return ModuleNames.findDirect(_.global_names.items, idx); }
    pub fn elemName(idx: u32): ([]const u8)? { return ModuleNames.findDirect(_.elem_names.items, idx); }
    pub fn dataName(idx: u32): ([]const u8)? { return ModuleNames.findDirect(_.data_names.items, idx); }
    pub fn tagName(idx: u32): ([]const u8)? { return ModuleNames.findDirect(_.tag_names.items, idx); }
    pub fn localName(func_idx: u32, local_idx: u32): ([]const u8)? {
        return ModuleNames.findIndirect(_.local_names.items, func_idx, local_idx);
    }

    /// Parse the payload of a custom `"name"` section into this `ModuleNames` table.
    pub fn parseNameSection(*_, payload: []const u8): !void {
        let r = BinaryReader.init(payload);
        while (!r.eof()) {
            const sub_id = try r.readByte();
            const sub_len: usize = @intCast(try r.readVarU32());
            const sub_slice = try r.readBytes(sub_len);
            let sr = BinaryReader.init(sub_slice);

            if (sub_id == 0) {
                _.module_name = try sr.readString();
            } else if (sub_id == 1) {
                try _.parseNameMap(&sr, &_.func_names);
            } else if (sub_id == 2) {
                try _.parseIndirectNameMap(&sr, &_.local_names);
            } else if (sub_id == 3) {
                try _.parseIndirectNameMap(&sr, &_.label_names);
            } else if (sub_id == 4) {
                try _.parseNameMap(&sr, &_.type_names);
            } else if (sub_id == 5) {
                try _.parseNameMap(&sr, &_.table_names);
            } else if (sub_id == 6) {
                try _.parseNameMap(&sr, &_.memory_names);
            } else if (sub_id == 7) {
                try _.parseNameMap(&sr, &_.global_names);
            } else if (sub_id == 8) {
                try _.parseNameMap(&sr, &_.elem_names);
            } else if (sub_id == 9) {
                try _.parseNameMap(&sr, &_.data_names);
            } else if (sub_id == 11) {
                try _.parseNameMap(&sr, &_.tag_names);
            }
        }
    }

    fn parseNameMap(*_, r: *BinaryReader, out: *std.ArrayListUnmanaged(NameEntry)): !void {
        const count = try r.readVarU32();
        let i: u32 = 0;
        while (i < count) {
            const idx = try r.readVarU32();
            const name = try r.readString();
            try out.append(_.allocator, NameEntry { index: idx, name: name });
            i += 1;
        }
    }

    fn parseIndirectNameMap(*_, r: *BinaryReader, out: *std.ArrayListUnmanaged(IndirectNameEntry)): !void {
        const pcount = try r.readVarU32();
        let i: u32 = 0;
        while (i < pcount) {
            const pidx = try r.readVarU32();
            const ccount = try r.readVarU32();
            let j: u32 = 0;
            while (j < ccount) {
                const cidx = try r.readVarU32();
                const name = try r.readString();
                try out.append(_.allocator, IndirectNameEntry { parent_index: pidx, child_index: cidx, name: name });
                j += 1;
            }
            i += 1;
        }
    }
}
