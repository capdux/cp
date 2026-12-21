// Core WebAssembly binary encoder (`\0asm\x01\0\0\0`) emitting all 13 standard sections + custom sections.
// Ported from crates.io/wast@264.0.0 src/core/binary.rs.

import { Span } from "../error.cp";
import { Index, MemArg } from "../token.cp";
import { ResolvedNames } from "../names.cp";
import {
    BinaryWriter,
    SectionBuilder,
    EncodeOptions,
    SEC_TYPE,
    SEC_IMPORT,
    SEC_FUNCTION,
    SEC_TABLE,
    SEC_MEMORY,
    SEC_GLOBAL,
    SEC_EXPORT,
    SEC_START,
    SEC_ELEMENT,
    SEC_CODE,
    SEC_DATA,
    SEC_DATA_COUNT,
    SEC_TAG,
} from "../encode.cp";
import { CustomPlaceKind, CustomPlaceAnchor } from "../annotation.cp";
import {
    ValType,
    ValTypeKind,
    RefType,
    HeapType,
    HeapTypeKind,
    StorageType,
    StorageTypeKind,
    FieldType,
    FuncType,
    CompositeType,
    CompositeTypeKind,
    SubType,
    TypeDef,
    BlockType,
    Limits,
    TableType,
    MemoryType,
    GlobalType,
} from "./types.cp";
import { Instruction, InstrKind, Expression } from "./expr.cp";
import { CatchKind } from "./expr_gc.cp";
import { ExportKind, exportKindByte } from "./import_export.cp";
import { Func, FuncKind } from "./func.cp";
import { Elem, ElemKind, ElemPayloadKind } from "./table.cp";
import { Data, DataKind } from "./memory.cp";
import { Module, ModuleKind, ModuleField, ModuleFieldKind } from "./module.cp";
import { resolveModule } from "./resolve.cp";

const std = @import("std");

/// Resolves and encodes a Core WebAssembly `Module` into a `.wasm` binary byte slice.
pub fn encodeCoreModule(alloc: std.mem.Allocator, module: *Module, opts: EncodeOptions): []u8! {
    if (module.kind == ModuleKind.Binary) {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        for (chunk of module.binary_chunks.items) {
            try out.appendSlice(alloc, chunk);
        }
        return out.toOwnedSlice(alloc);
    }

    let names = try resolveModule(alloc, module);
    defer names.deinit(alloc);

    let out = BinaryWriter.init(alloc);
    errdefer out.deinit();

    try out.writeCoreHeader();

    // Custom sections placed `before first`
    try emitCustomSectionsAt(alloc, &out, &module.fields, CustomPlaceKind.Before, CustomPlaceAnchor.First);

    // 1. Type Section (id = 1)
    try emitCustomSectionsAt(alloc, &out, &module.fields, CustomPlaceKind.Before, CustomPlaceAnchor.Type);
    try encodeTypeSection(alloc, &out, &module.fields);
    try emitCustomSectionsAt(alloc, &out, &module.fields, CustomPlaceKind.After, CustomPlaceAnchor.Type);

    // 2. Import Section (id = 2)
    try emitCustomSectionsAt(alloc, &out, &module.fields, CustomPlaceKind.Before, CustomPlaceAnchor.Import);
    try encodeImportSection(alloc, &out, &module.fields);
    try emitCustomSectionsAt(alloc, &out, &module.fields, CustomPlaceKind.After, CustomPlaceAnchor.Import);

    // 3. Function Section (id = 3)
    try emitCustomSectionsAt(alloc, &out, &module.fields, CustomPlaceKind.Before, CustomPlaceAnchor.Func);
    try encodeFunctionSection(alloc, &out, &module.fields);
    try emitCustomSectionsAt(alloc, &out, &module.fields, CustomPlaceKind.After, CustomPlaceAnchor.Func);

    // 4. Table Section (id = 4)
    try emitCustomSectionsAt(alloc, &out, &module.fields, CustomPlaceKind.Before, CustomPlaceAnchor.Table);
    try encodeTableSection(alloc, &out, &module.fields);
    try emitCustomSectionsAt(alloc, &out, &module.fields, CustomPlaceKind.After, CustomPlaceAnchor.Table);

    // 5. Memory Section (id = 5)
    try emitCustomSectionsAt(alloc, &out, &module.fields, CustomPlaceKind.Before, CustomPlaceAnchor.Memory);
    try encodeMemorySection(alloc, &out, &module.fields);
    try emitCustomSectionsAt(alloc, &out, &module.fields, CustomPlaceKind.After, CustomPlaceAnchor.Memory);

    // 13. Tag Section (id = 13, between Memory and Global per Exception Handling spec)
    try emitCustomSectionsAt(alloc, &out, &module.fields, CustomPlaceKind.Before, CustomPlaceAnchor.Tag);
    try encodeTagSection(alloc, &out, &module.fields);
    try emitCustomSectionsAt(alloc, &out, &module.fields, CustomPlaceKind.After, CustomPlaceAnchor.Tag);

    // 6. Global Section (id = 6)
    try emitCustomSectionsAt(alloc, &out, &module.fields, CustomPlaceKind.Before, CustomPlaceAnchor.Global);
    try encodeGlobalSection(alloc, &out, &module.fields);
    try emitCustomSectionsAt(alloc, &out, &module.fields, CustomPlaceKind.After, CustomPlaceAnchor.Global);

    // 7. Export Section (id = 7)
    try emitCustomSectionsAt(alloc, &out, &module.fields, CustomPlaceKind.Before, CustomPlaceAnchor.Export);
    try encodeExportSection(alloc, &out, &module.fields);
    try emitCustomSectionsAt(alloc, &out, &module.fields, CustomPlaceKind.After, CustomPlaceAnchor.Export);

    // 8. Start Section (id = 8)
    try emitCustomSectionsAt(alloc, &out, &module.fields, CustomPlaceKind.Before, CustomPlaceAnchor.Start);
    try encodeStartSection(alloc, &out, &module.fields);
    try emitCustomSectionsAt(alloc, &out, &module.fields, CustomPlaceKind.After, CustomPlaceAnchor.Start);

    // 9. Element Section (id = 9)
    try emitCustomSectionsAt(alloc, &out, &module.fields, CustomPlaceKind.Before, CustomPlaceAnchor.Elem);
    try encodeElementSection(alloc, &out, &module.fields);
    try emitCustomSectionsAt(alloc, &out, &module.fields, CustomPlaceKind.After, CustomPlaceAnchor.Elem);

    // 12. DataCount Section (id = 12, emitted before Code when bulk-memory data ops or passive data segments exist)
    try encodeDataCountSectionIfNeeded(alloc, &out, &module.fields);

    // 10. Code Section (id = 10)
    try emitCustomSectionsAt(alloc, &out, &module.fields, CustomPlaceKind.Before, CustomPlaceAnchor.Code);
    try encodeCodeSection(alloc, &out, &module.fields);
    try emitCustomSectionsAt(alloc, &out, &module.fields, CustomPlaceKind.After, CustomPlaceAnchor.Code);

    // 11. Data Section (id = 11)
    try emitCustomSectionsAt(alloc, &out, &module.fields, CustomPlaceKind.Before, CustomPlaceAnchor.Data);
    try encodeDataSection(alloc, &out, &module.fields);
    try emitCustomSectionsAt(alloc, &out, &module.fields, CustomPlaceKind.After, CustomPlaceAnchor.Data);

    // Optional `name` custom section
    if (opts.emit_name_section) {
        try encodeNameSection(alloc, &out, module, &names);
    }

    // Trailing custom sections (`end` / `after last`)
    try emitCustomSectionsAt(alloc, &out, &module.fields, CustomPlaceKind.End, CustomPlaceAnchor.Last);
    try emitCustomSectionsAt(alloc, &out, &module.fields, CustomPlaceKind.After, CustomPlaceAnchor.Last);

    return out.toOwnedSlice();
}

// ============================================================================
// Type Binary Encoding
// ============================================================================

pub fn writeHeapType(w: *BinaryWriter, ht: HeapType): void! {
    if (ht.shared) {
        try w.writeByte(0x65);
    }
    if (ht.kind == HeapTypeKind.Concrete) {
        const idx = try ht.index.unwrapNum();
        try w.writeS33(@as(i64, idx));
        return;
    }
    if (ht.kind == HeapTypeKind.Exact) {
        try w.writeByte(0x62);
        const idx = try ht.index.unwrapNum();
        try w.writeS33(@as(i64, idx));
        return;
    }
    try w.writeByte(ht.abstractByte());
}

pub fn writeRefType(w: *BinaryWriter, rt: RefType): void! {
    if (rt.nullable && !rt.heap.shared && rt.heap.kind != HeapTypeKind.Concrete && rt.heap.kind != HeapTypeKind.Exact) {
        try w.writeByte(rt.heap.abstractByte());
        return;
    }
    try w.writeByte(if (rt.nullable) 0x63 else 0x64);
    try writeHeapType(w, rt.heap);
}

pub fn writeValType(w: *BinaryWriter, vt: ValType): void! {
    switch (vt.kind) {
        ValTypeKind.I32 => try w.writeByte(0x7f),
        ValTypeKind.I64 => try w.writeByte(0x7e),
        ValTypeKind.F32 => try w.writeByte(0x7d),
        ValTypeKind.F64 => try w.writeByte(0x7c),
        ValTypeKind.V128 => try w.writeByte(0x7b),
        ValTypeKind.Ref => try writeRefType(w, vt.ref_type),
    }
}

pub fn writeStorageType(w: *BinaryWriter, st: StorageType): void! {
    switch (st.kind) {
        StorageTypeKind.I8 => try w.writeByte(0x78),
        StorageTypeKind.I16 => try w.writeByte(0x77),
        StorageTypeKind.Val => try writeValType(w, st.val),
    }
}

pub fn writeFieldType(w: *BinaryWriter, ft: FieldType): void! {
    try writeStorageType(w, ft.storage);
    try w.writeBool(ft.mutable);
}

pub fn writeCompositeType(w: *BinaryWriter, comp: *const CompositeType): void! {
    if (comp.shared) {
        try w.writeByte(0x65);
    }
    switch (comp.kind) {
        CompositeTypeKind.Func => {
            try w.writeByte(0x60);
            try w.writeUsize(comp.func.params.items.len);
            for (p of comp.func.params.items) {
                try writeValType(w, p.val_type);
            }
            try w.writeUsize(comp.func.results.items.len);
            for (r of comp.func.results.items) {
                try writeValType(w, r);
            }
        },
        CompositeTypeKind.Struct => {
            try w.writeByte(0x5f);
            try w.writeUsize(comp.struct_ty.fields.items.len);
            for (fld of comp.struct_ty.fields.items) {
                try writeFieldType(w, fld);
            }
        },
        CompositeTypeKind.Array => {
            try w.writeByte(0x5e);
            try writeFieldType(w, comp.array_ty.field);
        },
        CompositeTypeKind.Cont => {
            try w.writeByte(0x5d);
            const idx = try comp.cont_ty.func_type.unwrapNum();
            try w.writeU32(idx);
        },
    }
}

pub fn writeSubType(w: *BinaryWriter, st: *const SubType): void! {
    if (st.is_final && st.super_type == null) {
        try writeCompositeType(w, &st.composite);
        return;
    }
    try w.writeByte(if (st.is_final) 0x4f else 0x50);
    if (sup := st.super_type) {
        try w.writeU32(1);
        try w.writeU32(try sup.unwrapNum());
    } else {
        try w.writeU32(0);
    }
    try writeCompositeType(w, &st.composite);
}

pub fn writeLimits(w: *BinaryWriter, lim: Limits): void! {
    let flags: u8 = 0;
    if (lim.max != null) flags |= 0x01;
    if (lim.shared) flags |= 0x02;
    if (lim.is_64) flags |= 0x04;
    if (lim.page_size_log2 != null) flags |= 0x08;
    try w.writeByte(flags);
    if (lim.is_64) {
        try w.writeU64(lim.min);
        if (mx := lim.max) try w.writeU64(mx);
    } else {
        try w.writeU32(@as(u32, @intCast(lim.min)));
        if (mx := lim.max) try w.writeU32(@as(u32, @intCast(mx)));
    }
    if (ps := lim.page_size_log2) {
        try w.writeU32(ps);
    }
}

pub fn writeTableType(w: *BinaryWriter, tt: TableType): void! {
    try writeRefType(w, tt.elem);
    try writeLimits(w, tt.limits);
}

pub fn writeGlobalType(w: *BinaryWriter, gt: GlobalType): void! {
    try writeValType(w, gt.ty);
    let flags: u8 = 0;
    if (gt.mutable) flags |= 0x01;
    if (gt.shared) flags |= 0x02;
    try w.writeByte(flags);
}

pub fn writeBlockType(w: *BinaryWriter, bt: *const BlockType): void! {
    if (idx := bt.ty.index) {
        const n = try idx.unwrapNum();
        try w.writeS33(@as(i64, n));
        return;
    }
    if (ft := bt.ty.inline_ty) {
        if (ft.params.items.len == 0 && ft.results.items.len == 1) {
            try writeValType(w, ft.results.items[0]);
            return;
        }
    }
    try w.writeByte(0x40); // empty block type
}

pub fn writeMemArg(w: *BinaryWriter, ma: MemArg): void! {
    const align_log2 = ma.alignLog2();
    const mem_idx = try ma.memory.unwrapNum();
    if (mem_idx != 0) {
        try w.writeU32(align_log2 | 0x40);
        try w.writeU32(mem_idx);
    } else {
        try w.writeU32(align_log2);
    }
    try w.writeU64(ma.offset);
}

// ============================================================================
// Section Encoders
// ============================================================================

fn encodeTypeSection(alloc: std.mem.Allocator, out: *BinaryWriter, fields: *const std.ArrayListUnmanaged(ModuleField)): void! {
    let sec = SectionBuilder.init(alloc, SEC_TYPE);
    defer sec.deinit();

    for (f of fields.items) {
        if (f.kind == ModuleFieldKind.Type) {
            try writeSubType(&sec.writer, &f.type_def.?.sub_type);
            sec.increment();
        } else if (f.kind == ModuleFieldKind.Rec) {
            const rec = &f.rec_group.?;
            try sec.writer.writeByte(0x4e);
            try sec.writer.writeUsize(rec.types.items.len);
            for (td of rec.types.items) {
                try writeSubType(&sec.writer, &td.sub_type);
            }
            sec.increment();
        }
    }
    try sec.finishInto(out);
}

fn encodeImportSection(alloc: std.mem.Allocator, out: *BinaryWriter, fields: *const std.ArrayListUnmanaged(ModuleField)): void! {
    let sec = SectionBuilder.init(alloc, SEC_IMPORT);
    defer sec.deinit();

    for (f of fields.items) {
        if (f.kind != ModuleFieldKind.Import) continue;
        const imp = &f.import_item.?;
        try sec.writer.writeName(imp.module);
        try sec.writer.writeName(imp.field);
        try sec.writer.writeByte(exportKindByte(imp.item.kind));
        switch (imp.item.kind) {
            ExportKind.Func => {
                const tidx = try imp.item.func_ty.index.?.unwrapNum();
                try sec.writer.writeU32(tidx);
            },
            ExportKind.Table => try writeTableType(&sec.writer, imp.item.table_ty),
            ExportKind.Memory => try writeLimits(&sec.writer, imp.item.memory_ty.limits),
            ExportKind.Global => try writeGlobalType(&sec.writer, imp.item.global_ty),
            ExportKind.Tag => {
                try sec.writer.writeByte(0x00); // attribute byte (exception = 0)
                const tidx = try imp.item.tag_ty.ty.index.?.unwrapNum();
                try sec.writer.writeU32(tidx);
            },
        }
        sec.increment();
    }
    try sec.finishInto(out);
}

fn encodeFunctionSection(alloc: std.mem.Allocator, out: *BinaryWriter, fields: *const std.ArrayListUnmanaged(ModuleField)): void! {
    let sec = SectionBuilder.init(alloc, SEC_FUNCTION);
    defer sec.deinit();

    for (f of fields.items) {
        if (f.kind != ModuleFieldKind.Func) continue;
        const tidx = try f.func.?.ty.index.?.unwrapNum();
        try sec.writer.writeU32(tidx);
        sec.increment();
    }
    try sec.finishInto(out);
}

fn encodeTableSection(alloc: std.mem.Allocator, out: *BinaryWriter, fields: *const std.ArrayListUnmanaged(ModuleField)): void! {
    let sec = SectionBuilder.init(alloc, SEC_TABLE);
    defer sec.deinit();

    for (f of fields.items) {
        if (f.kind != ModuleFieldKind.Table) continue;
        const tbl = &f.table.?;
        if (tbl.init_expr != null) {
            try sec.writer.writeByte(0x40);
            try sec.writer.writeByte(0x00);
            try writeTableType(&sec.writer, tbl.ty);
            try writeExpression(&sec.writer, &tbl.init_expr.?);
        } else {
            try writeTableType(&sec.writer, tbl.ty);
        }
        sec.increment();
    }
    try sec.finishInto(out);
}

fn encodeMemorySection(alloc: std.mem.Allocator, out: *BinaryWriter, fields: *const std.ArrayListUnmanaged(ModuleField)): void! {
    let sec = SectionBuilder.init(alloc, SEC_MEMORY);
    defer sec.deinit();

    for (f of fields.items) {
        if (f.kind != ModuleFieldKind.Memory) continue;
        try writeLimits(&sec.writer, f.memory.?.ty.limits);
        sec.increment();
    }
    try sec.finishInto(out);
}

fn encodeTagSection(alloc: std.mem.Allocator, out: *BinaryWriter, fields: *const std.ArrayListUnmanaged(ModuleField)): void! {
    let sec = SectionBuilder.init(alloc, SEC_TAG);
    defer sec.deinit();

    for (f of fields.items) {
        if (f.kind != ModuleFieldKind.Tag) continue;
        try sec.writer.writeByte(0x00); // attribute: exception
        const tidx = try f.tag.?.ty.ty.index.?.unwrapNum();
        try sec.writer.writeU32(tidx);
        sec.increment();
    }
    try sec.finishInto(out);
}

fn encodeGlobalSection(alloc: std.mem.Allocator, out: *BinaryWriter, fields: *const std.ArrayListUnmanaged(ModuleField)): void! {
    let sec = SectionBuilder.init(alloc, SEC_GLOBAL);
    defer sec.deinit();

    for (f of fields.items) {
        if (f.kind != ModuleFieldKind.Global) continue;
        const g = &f.global.?;
        try writeGlobalType(&sec.writer, g.ty);
        try writeExpression(&sec.writer, &g.init_expr);
        sec.increment();
    }
    try sec.finishInto(out);
}

fn encodeExportSection(alloc: std.mem.Allocator, out: *BinaryWriter, fields: *const std.ArrayListUnmanaged(ModuleField)): void! {
    let sec = SectionBuilder.init(alloc, SEC_EXPORT);
    defer sec.deinit();

    for (f of fields.items) {
        if (f.kind != ModuleFieldKind.Export) continue;
        const exp = &f.export_item.?;
        try sec.writer.writeName(exp.name);
        try sec.writer.writeByte(exportKindByte(exp.kind));
        try sec.writer.writeU32(try exp.item.unwrapNum());
        sec.increment();
    }
    try sec.finishInto(out);
}

fn encodeStartSection(alloc: std.mem.Allocator, out: *BinaryWriter, fields: *const std.ArrayListUnmanaged(ModuleField)): void! {
    for (f of fields.items) {
        if (f.kind != ModuleFieldKind.Start) continue;
        let payload = BinaryWriter.init(alloc);
        defer payload.deinit();
        try payload.writeU32(try f.start.?.func.unwrapNum());
        try out.writeSection(SEC_START, payload.bytes());
        return;
    }
}

fn encodeElementSection(alloc: std.mem.Allocator, out: *BinaryWriter, fields: *const std.ArrayListUnmanaged(ModuleField)): void! {
    let sec = SectionBuilder.init(alloc, SEC_ELEMENT);
    defer sec.deinit();

    for (f of fields.items) {
        if (f.kind != ModuleFieldKind.Elem) continue;
        const el = &f.elem.?;
        const is_exprs = el.payload.kind == ElemPayloadKind.Exprs;
        let flags: u32 = 0;

        switch (el.kind) {
            ElemKind.Active => {
                const tbl_idx = try el.table.unwrapNum();
                if (tbl_idx != 0 || (is_exprs && !el.payload.elem_ty.eql(RefType.funcref()))) {
                    flags |= 0x02;
                }
            },
            ElemKind.Passive => {
                flags |= 0x01;
            },
            ElemKind.Declarative => {
                flags |= 0x03;
            },
        }
        if (is_exprs) flags |= 0x04;

        try sec.writer.writeU32(flags);
        if (el.kind == ElemKind.Active) {
            if ((flags & 0x02) != 0) {
                try sec.writer.writeU32(try el.table.unwrapNum());
            }
            try writeExpression(&sec.writer, &el.offset);
        }

        if ((flags & 0x03) != 0) {
            if (is_exprs) {
                try writeRefType(&sec.writer, el.payload.elem_ty);
            } else {
                try sec.writer.writeByte(0x00); // elemkind = funcref
            }
        }

        if (is_exprs) {
            try sec.writer.writeUsize(el.payload.exprs.items.len);
            for (ex of el.payload.exprs.items) {
                try writeExpression(&sec.writer, &ex);
            }
        } else {
            try sec.writer.writeUsize(el.payload.indices.items.len);
            for (idx of el.payload.indices.items) {
                try sec.writer.writeU32(try idx.unwrapNum());
            }
        }
        sec.increment();
    }
    try sec.finishInto(out);
}

fn encodeDataCountSectionIfNeeded(alloc: std.mem.Allocator, out: *BinaryWriter, fields: *const std.ArrayListUnmanaged(ModuleField)): void! {
    let data_count: u32 = 0;
    let needs_data_count: bool = false;

    for (f of fields.items) {
        if (f.kind == ModuleFieldKind.Data) {
            data_count += 1;
            if (f.data.?.kind == DataKind.Passive) {
                needs_data_count = true;
            }
        } else if (f.kind == ModuleFieldKind.Func) {
            for (inst of f.func.?.expr.instrs.items) {
                if (inst.kind == InstrKind.MemoryInit
                    || inst.kind == InstrKind.DataDrop
                    || inst.kind == InstrKind.GcArrayNewData
                    || inst.kind == InstrKind.GcArrayInitData)
                {
                    needs_data_count = true;
                }
            }
        }
    }

    if (needs_data_count) {
        let payload = BinaryWriter.init(alloc);
        defer payload.deinit();
        try payload.writeU32(data_count);
        try out.writeSection(SEC_DATA_COUNT, payload.bytes());
    }
}

fn encodeCodeSection(alloc: std.mem.Allocator, out: *BinaryWriter, fields: *const std.ArrayListUnmanaged(ModuleField)): void! {
    let sec = SectionBuilder.init(alloc, SEC_CODE);
    defer sec.deinit();

    for (f of fields.items) {
        if (f.kind != ModuleFieldKind.Func) continue;
        const fn_item = &f.func.?;

        let body = BinaryWriter.init(alloc);
        defer body.deinit();

        // Compress consecutive locals of identical ValType into (count, valtype) runs
        let runs: u32 = 0;
        let li: usize = 0;
        while (li < fn_item.locals.items.len) {
            const ty = fn_item.locals.items[li].ty;
            li += 1;
            while (li < fn_item.locals.items.len && fn_item.locals.items[li].ty.eql(ty)) {
                li += 1;
            }
            runs += 1;
        }
        try body.writeU32(runs);
        li = 0;
        while (li < fn_item.locals.items.len) {
            const ty = fn_item.locals.items[li].ty;
            let count: u32 = 1;
            li += 1;
            while (li < fn_item.locals.items.len && fn_item.locals.items[li].ty.eql(ty)) {
                count += 1;
                li += 1;
            }
            try body.writeU32(count);
            try writeValType(&body, ty);
        }

        try writeExpression(&body, &fn_item.expr);
        try sec.writer.writeByteVec(body.bytes());
        sec.increment();
    }
    try sec.finishInto(out);
}

fn encodeDataSection(alloc: std.mem.Allocator, out: *BinaryWriter, fields: *const std.ArrayListUnmanaged(ModuleField)): void! {
    let sec = SectionBuilder.init(alloc, SEC_DATA);
    defer sec.deinit();

    for (f of fields.items) {
        if (f.kind != ModuleFieldKind.Data) continue;
        const d = &f.data.?;
        if (d.kind == DataKind.Passive) {
            try sec.writer.writeU32(1);
        } else {
            const mem_idx = try d.memory.unwrapNum();
            if (mem_idx == 0) {
                try sec.writer.writeU32(0);
            } else {
                try sec.writer.writeU32(2);
                try sec.writer.writeU32(mem_idx);
            }
            try writeExpression(&sec.writer, &d.offset);
        }
        try sec.writer.writeUsize(d.totalByteLen());
        for (chunk of d.data.items) {
            try sec.writer.writeBytes(chunk);
        }
        sec.increment();
    }
    try sec.finishInto(out);
}

// ============================================================================
// Expression & Instruction Binary Encoding
// ============================================================================

pub fn writeExpression(w: *BinaryWriter, expr: *const Expression): void! {
    for (inst of expr.instrs.items) {
        try writeInstruction(w, &inst);
    }
    try w.writeByte(0x0b); // `end`
}

pub fn writeInstruction(w: *BinaryWriter, inst: *const Instruction): void! {
    switch (inst.kind) {
        InstrKind.SimpleOp => try w.writeByte(inst.opcode),
        InstrKind.Block => {
            try w.writeByte(0x02);
            try writeBlockType(w, &inst.block_type);
        },
        InstrKind.Loop => {
            try w.writeByte(0x03);
            try writeBlockType(w, &inst.block_type);
        },
        InstrKind.If => {
            try w.writeByte(0x04);
            try writeBlockType(w, &inst.block_type);
        },
        InstrKind.Else => try w.writeByte(0x05),
        InstrKind.End => try w.writeByte(0x0b),
        InstrKind.TryTable => {
            try w.writeByte(0x1f);
            try writeBlockType(w, &inst.block_type);
            try w.writeUsize(inst.catches.items.len);
            for (c of inst.catches.items) {
                switch (c.kind) {
                    CatchKind.Catch => {
                        try w.writeByte(0x00);
                        try w.writeU32(try c.tag.unwrapNum());
                        try w.writeU32(try c.label.unwrapNum());
                    },
                    CatchKind.CatchRef => {
                        try w.writeByte(0x01);
                        try w.writeU32(try c.tag.unwrapNum());
                        try w.writeU32(try c.label.unwrapNum());
                    },
                    CatchKind.CatchAll => {
                        try w.writeByte(0x02);
                        try w.writeU32(try c.label.unwrapNum());
                    },
                    CatchKind.CatchAllRef => {
                        try w.writeByte(0x03);
                        try w.writeU32(try c.label.unwrapNum());
                    },
                }
            }
        },
        InstrKind.Throw => {
            try w.writeByte(0x08);
            try w.writeU32(try inst.idx1.unwrapNum());
        },
        InstrKind.ThrowRef => try w.writeByte(0x0a),
        InstrKind.Br => {
            try w.writeByte(0x0c);
            try w.writeU32(try inst.idx1.unwrapNum());
        },
        InstrKind.BrIf => {
            try w.writeByte(0x0d);
            try w.writeU32(try inst.idx1.unwrapNum());
        },
        InstrKind.BrTable => {
            try w.writeByte(0x0e);
            const n = inst.br_targets.items.len;
            try w.writeUsize(n - 1);
            let k: usize = 0;
            while (k < n) {
                try w.writeU32(try inst.br_targets.items[k].unwrapNum());
                k += 1;
            }
        },
        InstrKind.Call => {
            try w.writeByte(0x10);
            try w.writeU32(try inst.idx1.unwrapNum());
        },
        InstrKind.CallIndirect => {
            try w.writeByte(0x11);
            try w.writeU32(try inst.type_use.index.?.unwrapNum());
            try w.writeU32(try inst.idx1.unwrapNum());
        },
        InstrKind.ReturnCall => {
            try w.writeByte(0x12);
            try w.writeU32(try inst.idx1.unwrapNum());
        },
        InstrKind.ReturnCallIndirect => {
            try w.writeByte(0x13);
            try w.writeU32(try inst.type_use.index.?.unwrapNum());
            try w.writeU32(try inst.idx1.unwrapNum());
        },
        InstrKind.CallRef => {
            try w.writeByte(0x14);
            try w.writeU32(try inst.idx1.unwrapNum());
        },
        InstrKind.ReturnCallRef => {
            try w.writeByte(0x15);
            try w.writeU32(try inst.idx1.unwrapNum());
        },
        InstrKind.Select => try w.writeByte(0x1b),
        InstrKind.SelectTyped => {
            try w.writeByte(0x1c);
            try w.writeUsize(inst.select_types.items.len);
            for (vt of inst.select_types.items) {
                try writeValType(w, vt);
            }
        },
        InstrKind.LocalGet => {
            try w.writeByte(0x20);
            try w.writeU32(try inst.idx1.unwrapNum());
        },
        InstrKind.LocalSet => {
            try w.writeByte(0x21);
            try w.writeU32(try inst.idx1.unwrapNum());
        },
        InstrKind.LocalTee => {
            try w.writeByte(0x22);
            try w.writeU32(try inst.idx1.unwrapNum());
        },
        InstrKind.GlobalGet => {
            try w.writeByte(0x23);
            try w.writeU32(try inst.idx1.unwrapNum());
        },
        InstrKind.GlobalSet => {
            try w.writeByte(0x24);
            try w.writeU32(try inst.idx1.unwrapNum());
        },
        InstrKind.TableGet => {
            try w.writeByte(0x25);
            try w.writeU32(try inst.idx1.unwrapNum());
        },
        InstrKind.TableSet => {
            try w.writeByte(0x26);
            try w.writeU32(try inst.idx1.unwrapNum());
        },
        InstrKind.MemOp => {
            try w.writeByte(inst.opcode);
            try writeMemArg(w, inst.mem_arg);
        },
        InstrKind.MemorySize => {
            try w.writeByte(0x3f);
            try w.writeU32(try inst.idx1.unwrapNum());
        },
        InstrKind.MemoryGrow => {
            try w.writeByte(0x40);
            try w.writeU32(try inst.idx1.unwrapNum());
        },
        InstrKind.I32Const => {
            try w.writeByte(0x41);
            try w.writeI32(inst.i32_val);
        },
        InstrKind.I64Const => {
            try w.writeByte(0x42);
            try w.writeI64(inst.i64_val);
        },
        InstrKind.F32Const => {
            try w.writeByte(0x43);
            try w.writeF32Bits(inst.f32_val.bits);
        },
        InstrKind.F64Const => {
            try w.writeByte(0x44);
            try w.writeF64Bits(inst.f64_val.bits);
        },
        InstrKind.RefNull => {
            try w.writeByte(0xd0);
            try writeHeapType(w, inst.heap_type);
        },
        InstrKind.RefIsNull => try w.writeByte(0xd1),
        InstrKind.RefFunc => {
            try w.writeByte(0xd2);
            try w.writeU32(try inst.idx1.unwrapNum());
        },
        InstrKind.RefEq => try w.writeByte(0xd3),
        InstrKind.RefAsNonNull => try w.writeByte(0xd4),
        InstrKind.BrOnNull => {
            try w.writeByte(0xd5);
            try w.writeU32(try inst.idx1.unwrapNum());
        },
        InstrKind.BrOnNonNull => {
            try w.writeByte(0xd6);
            try w.writeU32(try inst.idx1.unwrapNum());
        },
        InstrKind.PrefixedSimple => {
            try w.writePrefixedOp(inst.prefix, inst.sub_opcode);
        },
        InstrKind.PrefixedMemArg => {
            try w.writePrefixedOp(inst.prefix, inst.sub_opcode);
            try writeMemArg(w, inst.mem_arg);
        },
        InstrKind.SimdMemLane => {
            try w.writePrefixedOp(0xfd, inst.sub_opcode);
            try writeMemArg(w, inst.mem_arg);
            try w.writeByte(inst.lane);
        },
        InstrKind.SimdV128Const => {
            try w.writePrefixedOp(0xfd, 0x0c);
            try w.writeV128(inst.v128_val);
        },
        InstrKind.SimdShuffle => {
            try w.writePrefixedOp(0xfd, 0x0d);
            try w.writeV128(inst.v128_val);
        },
        InstrKind.SimdLane => {
            try w.writePrefixedOp(0xfd, inst.sub_opcode);
            try w.writeByte(inst.lane);
        },
        InstrKind.AtomicFence => {
            try w.writePrefixedOp(0xfe, 0x03);
            try w.writeByte(0x00);
        },
        InstrKind.MemoryInit => {
            try w.writePrefixedOp(0xfc, 0x08);
            try w.writeU32(try inst.idx1.unwrapNum());
            try w.writeU32(try inst.idx2.unwrapNum());
        },
        InstrKind.DataDrop => {
            try w.writePrefixedOp(0xfc, 0x09);
            try w.writeU32(try inst.idx1.unwrapNum());
        },
        InstrKind.MemoryCopy => {
            try w.writePrefixedOp(0xfc, 0x0a);
            try w.writeU32(try inst.idx1.unwrapNum());
            try w.writeU32(try inst.idx2.unwrapNum());
        },
        InstrKind.MemoryFill => {
            try w.writePrefixedOp(0xfc, 0x0b);
            try w.writeU32(try inst.idx1.unwrapNum());
        },
        InstrKind.TableInit => {
            try w.writePrefixedOp(0xfc, 0x0c);
            try w.writeU32(try inst.idx1.unwrapNum());
            try w.writeU32(try inst.idx2.unwrapNum());
        },
        InstrKind.ElemDrop => {
            try w.writePrefixedOp(0xfc, 0x0d);
            try w.writeU32(try inst.idx1.unwrapNum());
        },
        InstrKind.TableCopy => {
            try w.writePrefixedOp(0xfc, 0x0e);
            try w.writeU32(try inst.idx1.unwrapNum());
            try w.writeU32(try inst.idx2.unwrapNum());
        },
        InstrKind.TableGrow => {
            try w.writePrefixedOp(0xfc, 0x0f);
            try w.writeU32(try inst.idx1.unwrapNum());
        },
        InstrKind.TableSize => {
            try w.writePrefixedOp(0xfc, 0x10);
            try w.writeU32(try inst.idx1.unwrapNum());
        },
        InstrKind.TableFill => {
            try w.writePrefixedOp(0xfc, 0x11);
            try w.writeU32(try inst.idx1.unwrapNum());
        },
        InstrKind.GcTypeOp => {
            try w.writePrefixedOp(0xfb, inst.sub_opcode);
            try w.writeU32(try inst.idx1.unwrapNum());
        },
        InstrKind.GcStructField => {
            try w.writePrefixedOp(0xfb, inst.sub_opcode);
            try w.writeU32(try inst.idx1.unwrapNum());
            try w.writeU32(try inst.idx2.unwrapNum());
        },
        InstrKind.GcArrayNewFixed => {
            try w.writePrefixedOp(0xfb, 0x08);
            try w.writeU32(try inst.idx1.unwrapNum());
            try w.writeU32(inst.count);
        },
        InstrKind.GcArrayNewData, InstrKind.GcArrayNewElem, InstrKind.GcArrayCopy, InstrKind.GcArrayInitData, InstrKind.GcArrayInitElem => {
            try w.writePrefixedOp(0xfb, inst.sub_opcode);
            try w.writeU32(try inst.idx1.unwrapNum());
            try w.writeU32(try inst.idx2.unwrapNum());
        },
        InstrKind.GcRefTest, InstrKind.GcRefCast => {
            try w.writePrefixedOp(0xfb, inst.sub_opcode);
            try writeHeapType(w, inst.ref_type.heap);
        },
        InstrKind.GcBrOnCast => {
            try w.writePrefixedOp(0xfb, inst.sub_opcode);
            let flags: u8 = 0;
            if (inst.br_on_cast.from_type.nullable) flags |= 0x01;
            if (inst.br_on_cast.to_type.nullable) flags |= 0x02;
            try w.writeByte(flags);
            try w.writeU32(try inst.br_on_cast.label.unwrapNum());
            try writeHeapType(w, inst.br_on_cast.from_type.heap);
            try writeHeapType(w, inst.br_on_cast.to_type.heap);
        },
    }
}

// ============================================================================
// Custom & Name Sections
// ============================================================================

fn emitCustomSectionsAt(
    alloc: std.mem.Allocator,
    out: *BinaryWriter,
    fields: *const std.ArrayListUnmanaged(ModuleField),
    place_kind: CustomPlaceKind,
    anchor: CustomPlaceAnchor,
): void! {
    for (f of fields.items) {
        if (f.kind != ModuleFieldKind.Custom) continue;
        const c = &f.custom.?;
        const pl = c.place();
        if (pl.kind == place_kind && pl.anchor == anchor) {
            const payload = try c.encodePayload(alloc);
            defer { unsafe { alloc.free(payload); } }
            try out.writeCustomSection(c.name(), payload);
        }
    }
}

fn encodeNameSection(
    alloc: std.mem.Allocator,
    out: *BinaryWriter,
    module: *const Module,
    names: *const ResolvedNames,
): void! {
    let payload = BinaryWriter.init(alloc);
    defer payload.deinit();

    // Subsection 0: module name
    if (ann := module.name) {
        let sub = BinaryWriter.init(alloc);
        defer sub.deinit();
        try sub.writeName(ann.name);
        try payload.writeByte(0);
        try payload.writeByteVec(sub.bytes());
    } else if (mid := module.id) {
        if (!mid.isGensym()) {
            let sub = BinaryWriter.init(alloc);
            defer sub.deinit();
            try sub.writeName(mid.name);
            try payload.writeByte(0);
            try payload.writeByteVec(sub.bytes());
        }
    }

    // Subsection 1: function names
    if (names.funcs.entries.items.len > 0) {
        let sub = BinaryWriter.init(alloc);
        defer sub.deinit();
        let cnt: u32 = 0;
        for (e of names.funcs.entries.items) {
            if (!e.id.isGensym()) cnt += 1;
        }
        if (cnt > 0) {
            try sub.writeU32(cnt);
            for (e of names.funcs.entries.items) {
                if (!e.id.isGensym()) {
                    try sub.writeU32(e.index);
                    try sub.writeName(e.id.name);
                }
            }
            try payload.writeByte(1);
            try payload.writeByteVec(sub.bytes());
        }
    }

    if (payload.len() > 0) {
        try out.writeCustomSection("name", payload.bytes());
    }
}
