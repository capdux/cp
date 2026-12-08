// Core WebAssembly WAT AST S-expression pretty-printer (`WatFormatter`).
// Formats parsed or resolved Core `Module` ASTs back into canonical WAT source text.

import { Id, Index, IndexKind, MemArg } from "../token.cp";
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
    TypeUse,
    BlockType,
    Limits,
    TableType,
    MemoryType,
    GlobalType,
} from "./types.cp";
import { Instruction, InstrKind, Expression } from "./expr.cp";
import { simpleOpName } from "./expr_stack.cp";
import { ExportKind } from "./import_export.cp";
import { ElemKind, ElemPayloadKind } from "./table.cp";
import { DataKind } from "./memory.cp";
import { Module, ModuleKind, ModuleFieldKind } from "./module.cp";

const std = @import("std");

/// Indenting S-expression formatter for Core WebAssembly WAT ASTs.
pub struct WatFormatter {
    pub alloc: std.mem.Allocator,
    pub out: std.ArrayListUnmanaged(u8),
    pub indent_level: usize,

    pub static fn init(alloc: std.mem.Allocator): WatFormatter {
        return WatFormatter {
            alloc: alloc,
            out: std.ArrayListUnmanaged(u8).empty,
            indent_level: 0,
        };
    }

    pub fn deinit(*_) {
        _.out.deinit(_.alloc);
    }

    pub fn toOwnedSlice(*_): []u8! {
        return _.out.toOwnedSlice(_.alloc);
    }

    pub fn write(*_, s: []const u8): void! {
        try _.out.appendSlice(_.alloc, s);
    }

    pub fn writeByte(*_, b: u8): void! {
        try _.out.append(_.alloc, b);
    }

    pub fn writeNewline(*_): void! {
        try _.out.append(_.alloc, '\n');
        let i: usize = 0;
        while (i < _.indent_level) {
            try _.out.appendSlice(_.alloc, "  ");
            i += 1;
        }
    }

    pub fn writeU64(*_, v: u64): void! {
        let buf: [24]u8 = undefined;
        let pos: usize = 24;
        if (v == 0) {
            try _.writeByte('0');
            return;
        }
        let n = v;
        while (n > 0) {
            pos -= 1;
            buf[pos] = @as(u8, @intCast('0' + (n % 10)));
            n /= 10;
        }
        try _.write(buf[pos..24]);
    }

    pub fn writeI64(*_, v: i64): void! {
        if (v < 0) {
            try _.writeByte('-');
            if (v == -9223372036854775808) {
                try _.write("9223372036854775808");
                return;
            }
            try _.writeU64(@as(u64, @intCast(-v)));
        } else {
            try _.writeU64(@as(u64, @intCast(v)));
        }
    }

    pub fn writeQuotedString(*_, s: []const u8): void! {
        try _.writeByte('"');
        for (c of s) {
            switch (c) {
                '"' => try _.write("\\\""),
                '\\' => try _.write("\\\\"),
                '\n' => try _.write("\\n"),
                '\r' => try _.write("\\r"),
                '\t' => try _.write("\\t"),
                else => {
                    if (c >= 0x20 && c < 0x7f) {
                        try _.writeByte(c);
                    } else {
                        const hex = "0123456789abcdef";
                        try _.writeByte('\\');
                        try _.writeByte(hex[(c >> 4) & 0x0f]);
                        try _.writeByte(hex[c & 0x0f]);
                    }
                },
            }
        }
        try _.writeByte('"');
    }

    pub fn writeId(*_, id: Id): void! {
        try _.writeByte('$');
        try _.write(id.name);
    }

    pub fn writeIndex(*_, idx: Index): void! {
        if (idx.kind == IndexKind.Num) {
            try _.writeU64(@as(u64, idx.num));
        } else {
            try _.writeId(idx.id);
        }
    }

    pub fn writeHeapType(*_, ht: HeapType): void! {
        if (ht.shared) try _.write("(shared ");
        switch (ht.kind) {
            HeapTypeKind.Func => try _.write("func"),
            HeapTypeKind.Extern => try _.write("extern"),
            HeapTypeKind.Any => try _.write("any"),
            HeapTypeKind.Eq => try _.write("eq"),
            HeapTypeKind.I31 => try _.write("i31"),
            HeapTypeKind.Struct => try _.write("struct"),
            HeapTypeKind.Array => try _.write("array"),
            HeapTypeKind.NoFunc => try _.write("nofunc"),
            HeapTypeKind.NoExtern => try _.write("noextern"),
            HeapTypeKind.None => try _.write("none"),
            HeapTypeKind.Exn => try _.write("exn"),
            HeapTypeKind.NoExn => try _.write("noexn"),
            HeapTypeKind.Cont => try _.write("cont"),
            HeapTypeKind.NoCont => try _.write("nocont"),
            HeapTypeKind.Concrete => try _.writeIndex(ht.index),
            HeapTypeKind.Exact => {
                try _.write("(exact ");
                try _.writeIndex(ht.index);
                try _.writeByte(')');
            },
        }
        if (ht.shared) try _.writeByte(')');
    }

    pub fn writeRefType(*_, rt: RefType): void! {
        if (rt.nullable && !rt.heap.shared) {
            switch (rt.heap.kind) {
                HeapTypeKind.Func => { try _.write("funcref"); return; },
                HeapTypeKind.Extern => { try _.write("externref"); return; },
                HeapTypeKind.Any => { try _.write("anyref"); return; },
                HeapTypeKind.Eq => { try _.write("eqref"); return; },
                HeapTypeKind.I31 => { try _.write("i31ref"); return; },
                HeapTypeKind.Struct => { try _.write("structref"); return; },
                HeapTypeKind.Array => { try _.write("arrayref"); return; },
                HeapTypeKind.Exn => { try _.write("exnref"); return; },
                else => {},
            }
        }
        try _.write("(ref ");
        if (rt.nullable) try _.write("null ");
        try _.writeHeapType(rt.heap);
        try _.writeByte(')');
    }

    pub fn writeValType(*_, vt: ValType): void! {
        switch (vt.kind) {
            ValTypeKind.I32 => try _.write("i32"),
            ValTypeKind.I64 => try _.write("i64"),
            ValTypeKind.F32 => try _.write("f32"),
            ValTypeKind.F64 => try _.write("f64"),
            ValTypeKind.V128 => try _.write("v128"),
            ValTypeKind.Ref => try _.writeRefType(vt.ref_type),
        }
    }

    pub fn writeStorageType(*_, st: StorageType): void! {
        switch (st.kind) {
            StorageTypeKind.I8 => try _.write("i8"),
            StorageTypeKind.I16 => try _.write("i16"),
            StorageTypeKind.Val => try _.writeValType(st.val),
        }
    }

    pub fn writeLimits(*_, lim: Limits): void! {
        if (lim.is_64) try _.write("i64 ");
        try _.writeU64(lim.min);
        if (mx := lim.max) {
            try _.writeByte(' ');
            try _.writeU64(mx);
        }
        if (lim.shared) try _.write(" shared");
    }

    pub fn writeGlobalType(*_, gt: GlobalType): void! {
        if (gt.mutable) {
            try _.write("(mut ");
            try _.writeValType(gt.ty);
            try _.writeByte(')');
        } else {
            try _.writeValType(gt.ty);
        }
    }

    pub fn writeFuncType(*_, ft: *const FuncType): void! {
        for (p of ft.params.items) {
            try _.write(" (param ");
            if (pid := p.id) {
                try _.writeId(pid);
                try _.writeByte(' ');
            }
            try _.writeValType(p.val_type);
            try _.writeByte(')');
        }
        for (r of ft.results.items) {
            try _.write(" (result ");
            try _.writeValType(r);
            try _.writeByte(')');
        }
    }

    pub fn writeTypeUse(*_, tu: *const TypeUse): void! {
        if (idx := tu.index) {
            try _.write(" (type ");
            try _.writeIndex(idx);
            try _.writeByte(')');
        }
        if (tu.inline_ty != null) {
            try _.writeFuncType(&tu.inline_ty.?);
        }
    }

    pub fn writeExportKind(*_, kind: ExportKind): void! {
        switch (kind) {
            ExportKind.Func => try _.write("func"),
            ExportKind.Table => try _.write("table"),
            ExportKind.Memory => try _.write("memory"),
            ExportKind.Global => try _.write("global"),
            ExportKind.Tag => try _.write("tag"),
        }
    }

    pub fn writeMemArg(*_, ma: MemArg): void! {
        if (ma.has_explicit_memory) {
            try _.writeByte(' ');
            try _.writeIndex(ma.memory);
        }
        if (ma.offset != 0) {
            try _.write(" offset=");
            try _.writeU64(ma.offset);
        }
        if (ma.align_val > 1) {
            try _.write(" align=");
            try _.writeU64(ma.align_val);
        }
    }

    pub fn writeInstruction(*_, inst: *const Instruction): void! {
        switch (inst.kind) {
            InstrKind.SimpleOp => try _.write(simpleOpName(inst.opcode)),
            InstrKind.Block => {
                try _.write("block");
                if (lbl := inst.block_type.label) {
                    try _.writeByte(' ');
                    try _.writeId(lbl);
                }
                try _.writeTypeUse(&inst.block_type.ty);
            },
            InstrKind.Loop => {
                try _.write("loop");
                if (lbl := inst.block_type.label) {
                    try _.writeByte(' ');
                    try _.writeId(lbl);
                }
                try _.writeTypeUse(&inst.block_type.ty);
            },
            InstrKind.If => {
                try _.write("if");
                if (lbl := inst.block_type.label) {
                    try _.writeByte(' ');
                    try _.writeId(lbl);
                }
                try _.writeTypeUse(&inst.block_type.ty);
            },
            InstrKind.Else => try _.write("else"),
            InstrKind.End => try _.write("end"),
            InstrKind.Br => {
                try _.write("br ");
                try _.writeIndex(inst.idx1);
            },
            InstrKind.BrIf => {
                try _.write("br_if ");
                try _.writeIndex(inst.idx1);
            },
            InstrKind.BrTable => {
                try _.write("br_table");
                for (t of inst.br_targets.items) {
                    try _.writeByte(' ');
                    try _.writeIndex(t);
                }
            },
            InstrKind.Call => {
                try _.write("call ");
                try _.writeIndex(inst.idx1);
            },
            InstrKind.ReturnCall => {
                try _.write("return_call ");
                try _.writeIndex(inst.idx1);
            },
            InstrKind.CallIndirect => {
                try _.write("call_indirect ");
                try _.writeIndex(inst.idx1);
                try _.writeTypeUse(&inst.type_use);
            },
            InstrKind.Select => try _.write("select"),
            InstrKind.LocalGet => {
                try _.write("local.get ");
                try _.writeIndex(inst.idx1);
            },
            InstrKind.LocalSet => {
                try _.write("local.set ");
                try _.writeIndex(inst.idx1);
            },
            InstrKind.LocalTee => {
                try _.write("local.tee ");
                try _.writeIndex(inst.idx1);
            },
            InstrKind.GlobalGet => {
                try _.write("global.get ");
                try _.writeIndex(inst.idx1);
            },
            InstrKind.GlobalSet => {
                try _.write("global.set ");
                try _.writeIndex(inst.idx1);
            },
            InstrKind.TableGet => {
                try _.write("table.get ");
                try _.writeIndex(inst.idx1);
            },
            InstrKind.TableSet => {
                try _.write("table.set ");
                try _.writeIndex(inst.idx1);
            },
            InstrKind.MemOp => {
                try _.write(simpleOpName(inst.opcode));
                try _.writeMemArg(inst.mem_arg);
            },
            InstrKind.MemorySize => {
                try _.write("memory.size ");
                try _.writeIndex(inst.idx1);
            },
            InstrKind.MemoryGrow => {
                try _.write("memory.grow ");
                try _.writeIndex(inst.idx1);
            },
            InstrKind.I32Const => {
                try _.write("i32.const ");
                try _.writeI64(@as(i64, inst.i32_val));
            },
            InstrKind.I64Const => {
                try _.write("i64.const ");
                try _.writeI64(inst.i64_val);
            },
            InstrKind.F32Const => {
                try _.write("f32.const 0x");
                try _.writeU64(@as(u64, inst.f32_val.bits));
            },
            InstrKind.F64Const => {
                try _.write("f64.const 0x");
                try _.writeU64(inst.f64_val.bits);
            },
            InstrKind.RefNull => {
                try _.write("ref.null ");
                try _.writeHeapType(inst.heap_type);
            },
            InstrKind.RefIsNull => try _.write("ref.is_null"),
            InstrKind.RefFunc => {
                try _.write("ref.func ");
                try _.writeIndex(inst.idx1);
            },
            InstrKind.Throw => {
                try _.write("throw ");
                try _.writeIndex(inst.idx1);
            },
            InstrKind.ThrowRef => try _.write("throw_ref"),
            else => try _.write("nop"),
        }
    }

    pub fn writeModule(*_, m: *const Module): void! {
        try _.write("(module");
        if (mid := m.id) {
            try _.writeByte(' ');
            try _.writeId(mid);
        }
        if (m.kind == ModuleKind.Binary) {
            try _.write(" binary");
            for (chunk of m.binary_chunks.items) {
                try _.writeByte(' ');
                try _.writeQuotedString(chunk);
            }
            try _.writeByte(')');
            return;
        }
        if (m.fields.items.len == 0) {
            try _.writeByte(')');
            return;
        }
        _.indent_level += 1;
        for (f of m.fields.items) {
            try _.writeNewline();
            switch (f.kind) {
                ModuleFieldKind.Type => {
                    const td = &f.type_def.?;
                    try _.write("(type");
                    if (tid := td.id) {
                        try _.writeByte(' ');
                        try _.writeId(tid);
                    }
                    if (td.sub_type.composite.kind == CompositeTypeKind.Func) {
                        try _.write(" (func");
                        try _.writeFuncType(&td.sub_type.composite.func);
                        try _.write(")");
                    }
                    try _.writeByte(')');
                },
                ModuleFieldKind.Import => {
                    const imp = &f.import_item.?;
                    try _.write("(import ");
                    try _.writeQuotedString(imp.module);
                    try _.writeByte(' ');
                    try _.writeQuotedString(imp.field);
                    try _.write(" (");
                    try _.writeExportKind(imp.item.kind);
                    if (iid := imp.item.id) {
                        try _.writeByte(' ');
                        try _.writeId(iid);
                    }
                    if (imp.item.kind == ExportKind.Func) {
                        try _.writeTypeUse(&imp.item.func_ty);
                    } else if (imp.item.kind == ExportKind.Memory) {
                        try _.writeByte(' ');
                        try _.writeLimits(imp.item.memory_ty.limits);
                    } else if (imp.item.kind == ExportKind.Global) {
                        try _.writeByte(' ');
                        try _.writeGlobalType(imp.item.global_ty);
                    }
                    try _.write("))");
                },
                ModuleFieldKind.Func => {
                    const fn_item = &f.func.?;
                    try _.write("(func");
                    if (fid := fn_item.id) {
                        try _.writeByte(' ');
                        try _.writeId(fid);
                    }
                    try _.writeTypeUse(&fn_item.ty);
                    for (loc of fn_item.locals.items) {
                        try _.write(" (local ");
                        if (lid := loc.id) {
                            try _.writeId(lid);
                            try _.writeByte(' ');
                        }
                        try _.writeValType(loc.ty);
                        try _.writeByte(')');
                    }
                    _.indent_level += 1;
                    for (inst of fn_item.expr.instrs.items) {
                        try _.writeNewline();
                        try _.writeInstruction(&inst);
                    }
                    _.indent_level -= 1;
                    try _.writeByte(')');
                },
                ModuleFieldKind.Memory => {
                    const mem = &f.memory.?;
                    try _.write("(memory");
                    if (id := mem.id) {
                        try _.writeByte(' ');
                        try _.writeId(id);
                    }
                    try _.writeByte(' ');
                    try _.writeLimits(mem.ty.limits);
                    try _.writeByte(')');
                },
                ModuleFieldKind.Table => {
                    const tbl = &f.table.?;
                    try _.write("(table");
                    if (id := tbl.id) {
                        try _.writeByte(' ');
                        try _.writeId(id);
                    }
                    try _.writeByte(' ');
                    try _.writeLimits(tbl.ty.limits);
                    try _.writeByte(' ');
                    try _.writeRefType(tbl.ty.elem);
                    try _.writeByte(')');
                },
                ModuleFieldKind.Global => {
                    const g = &f.global.?;
                    try _.write("(global");
                    if (id := g.id) {
                        try _.writeByte(' ');
                        try _.writeId(id);
                    }
                    try _.writeByte(' ');
                    try _.writeGlobalType(g.ty);
                    for (inst of g.init_expr.instrs.items) {
                        try _.write(" (");
                        try _.writeInstruction(&inst);
                        try _.writeByte(')');
                    }
                    try _.writeByte(')');
                },
                ModuleFieldKind.Export => {
                    const exp = &f.export_item.?;
                    try _.write("(export ");
                    try _.writeQuotedString(exp.name);
                    try _.write(" (");
                    try _.writeExportKind(exp.kind);
                    try _.writeByte(' ');
                    try _.writeIndex(exp.item);
                    try _.write("))");
                },
                ModuleFieldKind.Start => {
                    try _.write("(start ");
                    try _.writeIndex(f.start.?.func);
                    try _.writeByte(')');
                },
                ModuleFieldKind.Data => {
                    const d = &f.data.?;
                    try _.write("(data");
                    if (d.kind == DataKind.Active) {
                        for (inst of d.offset.instrs.items) {
                            try _.write(" (");
                            try _.writeInstruction(&inst);
                            try _.writeByte(')');
                        }
                    }
                    for (chunk of d.data.items) {
                        try _.writeByte(' ');
                        try _.writeQuotedString(chunk);
                    }
                    try _.writeByte(')');
                },
                else => {
                    try _.write("(; field ;)");
                },
            }
        }
        _.indent_level -= 1;
        try _.writeNewline();
        try _.writeByte(')');
    }
}

/// Formats a Core `Module` AST into a newly allocated WAT string.
pub fn formatCoreModule(alloc: std.mem.Allocator, m: *const Module): []u8! {
    let fmt = WatFormatter.init(alloc);
    errdefer fmt.deinit();
    try fmt.writeModule(m);
    return fmt.toOwnedSlice();
}
