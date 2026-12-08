// Core WebAssembly WAT expansion (de-inlining imports/exports/data/elem, type synthesis)
// and full symbolic `$id` -> numeric index resolution.
// Ported from crates.io/wast@264.0.0 src/core/resolve/{mod,deinline_import_export,types,names}.rs.

import { Span } from "../error.cp";
import { Id, Index, IndexKind } from "../token.cp";
import { Gensym, Namespace, LabelStack, ResolvedNames } from "../names.cp";
import {
    ValType,
    ValTypeKind,
    RefType,
    HeapType,
    HeapTypeKind,
    StorageType,
    StorageTypeKind,
    FuncType,
    CompositeType,
    CompositeTypeKind,
    SubType,
    TypeDef,
    TypeUse,
    BlockType,
    TagType,
} from "./types.cp";
import { Instruction, InstrKind, Expression } from "./expr.cp";
import { CatchKind } from "./expr_gc.cp";
import { Import, Export, ExportKind, ItemSig, InlineExport } from "./import_export.cp";
import { Func, FuncKind, Tag, TagKind } from "./func.cp";
import { Table, TableKind, Elem, ElemKind, ElemPayload, ElemPayloadKind } from "./table.cp";
import { Memory, MemoryKind, Data, DataKind } from "./memory.cp";
import { Global, GlobalKind } from "./global.cp";
import { Module, ModuleKind, ModuleField, ModuleFieldKind } from "./module.cp";

const std = @import("std");

/// Struct field namespace entry mapping (struct_type_index, field_id) -> field_index.
struct StructFieldEntry {
    type_idx: u32,
    field_id: Id,
    field_idx: u32,
}

/// Resolves and expands a Core WebAssembly `Module` in place, returning the resolved `ResolvedNames`.
pub fn resolveModule(alloc: std.mem.Allocator, module: *Module): ResolvedNames! {
    let names = ResolvedNames.init();
    errdefer names.deinit(alloc);

    if (module.kind == ModuleKind.Binary) {
        return names;
    }

    let gensym = Gensym.init();

    // Pass 1: De-inline imports, exports, inline table elems, and inline memory data.
    try deinlineFields(alloc, &module.fields, &gensym);

    // Pass 2: Register type definitions and expand inline `TypeUse` signatures.
    try expandTypes(alloc, &module.fields, &names.types);

    // Pass 3: Register all module-level index spaces (imports before local definitions).
    let struct_fields = std.ArrayListUnmanaged(StructFieldEntry).empty;
    defer struct_fields.deinit(alloc);
    try registerModuleNames(alloc, &module.fields, &names, &struct_fields);

    // Pass 4: Resolve all symbolic `$id` references across all fields and expressions.
    try resolveAllFields(alloc, &module.fields, &names, &struct_fields);

    return names;
}

/// Pass 1: Expands inline imports, inline exports, inline memory data, and inline table elems.
fn deinlineFields(alloc: std.mem.Allocator, fields: *std.ArrayListUnmanaged(ModuleField), gensym: *Gensym): void! {
    let expanded = std.ArrayListUnmanaged(ModuleField).empty;
    errdefer {
        let k: usize = 0;
        while (k < expanded.items.len) {
            expanded.items[k].deinit(alloc);
            k += 1;
        }
        expanded.deinit(alloc);
    }

    let i: usize = 0;
    while (i < fields.items.len) {
        let field = fields.items[i];
        i += 1;

        switch (field.kind) {
            ModuleFieldKind.Func => {
                let f = field.func.?;
                const f_id = if (f.exports.len() > 0) gensym.fill(f.span, &f.id) else f.id;
                let pending_exports = f.exports;
                f.exports = InlineExport.init();

                if (f.kind == FuncKind.Import) {
                    const imp_info = f.inline_import.?;
                    const sig = ItemSig.initFunc(f.span, f.id, f.name, f.ty);
                    f.ty = TypeUse.empty();
                    f.locals.deinit(alloc);
                    f.expr.deinit(alloc);
                    try expanded.append(alloc, ModuleField.fromImport(Import {
                        span: f.span,
                        module: imp_info.module,
                        field: imp_info.field,
                        item: sig,
                    }));
                } else {
                    try expanded.append(alloc, ModuleField.fromFunc(f));
                }

                for (exp_name of pending_exports.names.items) {
                    try expanded.append(alloc, ModuleField.fromExport(Export.init(
                        f.span,
                        exp_name,
                        ExportKind.Func,
                        Index.fromId(f_id.?),
                    )));
                }
                pending_exports.deinit(alloc);
            },
            ModuleFieldKind.Table => {
                let t = field.table.?;
                const need_id = t.exports.len() > 0 || t.kind == TableKind.InlineElem;
                const t_id = if (need_id) gensym.fill(t.span, &t.id) else t.id;
                let pending_exports = t.exports;
                t.exports = InlineExport.init();

                if (t.kind == TableKind.Import) {
                    const imp_info = t.inline_import.?;
                    const sig = ItemSig.initTable(t.span, t.id, t.name, t.ty);
                    try expanded.append(alloc, ModuleField.fromImport(Import {
                        span: t.span,
                        module: imp_info.module,
                        field: imp_info.field,
                        item: sig,
                    }));
                } else if (t.kind == TableKind.InlineElem) {
                    const pay = t.inline_elem.?;
                    t.inline_elem = null;
                    t.kind = TableKind.Normal;
                    try expanded.append(alloc, ModuleField.fromTable(t));

                    // Synthesize active elem segment at offset 0
                    let off = Expression.init();
                    let c0 = Instruction.init(if (t.ty.limits.is_64) InstrKind.I64Const else InstrKind.I32Const, t.span);
                    c0.i32_val = 0;
                    c0.i64_val = 0;
                    try off.instrs.append(alloc, c0);
                    try expanded.append(alloc, ModuleField.fromElem(Elem {
                        span: t.span,
                        id: null,
                        name: null,
                        kind: ElemKind.Active,
                        table: Index.fromId(t_id.?),
                        has_explicit_table: true,
                        offset: off,
                        payload: pay,
                    }));
                } else {
                    try expanded.append(alloc, ModuleField.fromTable(t));
                }

                for (exp_name of pending_exports.names.items) {
                    try expanded.append(alloc, ModuleField.fromExport(Export.init(
                        t.span,
                        exp_name,
                        ExportKind.Table,
                        Index.fromId(t_id.?),
                    )));
                }
                pending_exports.deinit(alloc);
            },
            ModuleFieldKind.Memory => {
                let m = field.memory.?;
                const need_id = m.exports.len() > 0 || m.kind == MemoryKind.InlineData;
                const m_id = if (need_id) gensym.fill(m.span, &m.id) else m.id;
                let pending_exports = m.exports;
                m.exports = InlineExport.init();

                if (m.kind == MemoryKind.Import) {
                    const imp_info = m.inline_import.?;
                    const sig = ItemSig.initMemory(m.span, m.id, m.name, m.ty);
                    m.inline_data.deinit(alloc);
                    try expanded.append(alloc, ModuleField.fromImport(Import {
                        span: m.span,
                        module: imp_info.module,
                        field: imp_info.field,
                        item: sig,
                    }));
                } else if (m.kind == MemoryKind.InlineData) {
                    const chunks = m.inline_data;
                    m.inline_data = std.ArrayListUnmanaged([]const u8).empty;
                    m.kind = MemoryKind.Normal;
                    try expanded.append(alloc, ModuleField.fromMemory(m));

                    // Synthesize active data segment at offset 0
                    let off = Expression.init();
                    let c0 = Instruction.init(if (m.ty.limits.is_64) InstrKind.I64Const else InstrKind.I32Const, m.span);
                    c0.i32_val = 0;
                    c0.i64_val = 0;
                    try off.instrs.append(alloc, c0);
                    try expanded.append(alloc, ModuleField.fromData(Data {
                        span: m.span,
                        id: null,
                        name: null,
                        kind: DataKind.Active,
                        memory: Index.fromId(m_id.?),
                        has_explicit_memory: true,
                        offset: off,
                        data: chunks,
                    }));
                } else {
                    try expanded.append(alloc, ModuleField.fromMemory(m));
                }

                for (exp_name of pending_exports.names.items) {
                    try expanded.append(alloc, ModuleField.fromExport(Export.init(
                        m.span,
                        exp_name,
                        ExportKind.Memory,
                        Index.fromId(m_id.?),
                    )));
                }
                pending_exports.deinit(alloc);
            },
            ModuleFieldKind.Global => {
                let g = field.global.?;
                const g_id = if (g.exports.len() > 0) gensym.fill(g.span, &g.id) else g.id;
                let pending_exports = g.exports;
                g.exports = InlineExport.init();

                if (g.kind == GlobalKind.Import) {
                    const imp_info = g.inline_import.?;
                    const sig = ItemSig.initGlobal(g.span, g.id, g.name, g.ty);
                    g.init_expr.deinit(alloc);
                    try expanded.append(alloc, ModuleField.fromImport(Import {
                        span: g.span,
                        module: imp_info.module,
                        field: imp_info.field,
                        item: sig,
                    }));
                } else {
                    try expanded.append(alloc, ModuleField.fromGlobal(g));
                }

                for (exp_name of pending_exports.names.items) {
                    try expanded.append(alloc, ModuleField.fromExport(Export.init(
                        g.span,
                        exp_name,
                        ExportKind.Global,
                        Index.fromId(g_id.?),
                    )));
                }
                pending_exports.deinit(alloc);
            },
            ModuleFieldKind.Tag => {
                let tg = field.tag.?;
                const tg_id = if (tg.exports.len() > 0) gensym.fill(tg.span, &tg.id) else tg.id;
                let pending_exports = tg.exports;
                tg.exports = InlineExport.init();

                if (tg.kind == TagKind.Import) {
                    const imp_info = tg.inline_import.?;
                    const sig = ItemSig.initTag(tg.span, tg.id, tg.name, tg.ty);
                    tg.ty = TagType { ty: TypeUse.empty() };
                    try expanded.append(alloc, ModuleField.fromImport(Import {
                        span: tg.span,
                        module: imp_info.module,
                        field: imp_info.field,
                        item: sig,
                    }));
                } else {
                    try expanded.append(alloc, ModuleField.fromTag(tg));
                }

                for (exp_name of pending_exports.names.items) {
                    try expanded.append(alloc, ModuleField.fromExport(Export.init(
                        tg.span,
                        exp_name,
                        ExportKind.Tag,
                        Index.fromId(tg_id.?),
                    )));
                }
                pending_exports.deinit(alloc);
            },
            else => {
                try expanded.append(alloc, field);
            },
        }
    }

    fields.deinit(alloc);
    fields.* = expanded;
}

/// Entry tracking a known top-level non-rec `FuncType` for deduplication.
struct FuncTypeEntry {
    type_idx: u32,
    field_idx: usize,
}

/// Pass 2: Registers explicit `(type ...)` / `(rec ...)` definitions and synthesizes types for inline `TypeUse`.
fn expandTypes(
    alloc: std.mem.Allocator,
    fields: *std.ArrayListUnmanaged(ModuleField),
    type_ns: *Namespace,
): void! {
    let known_funcs = std.ArrayListUnmanaged(FuncTypeEntry).empty;
    defer known_funcs.deinit(alloc);

    // 2a. Register all explicit types first.
    let i: usize = 0;
    while (i < fields.items.len) {
        const f = &fields.items[i];
        if (f.kind == ModuleFieldKind.Type) {
            const td = &f.type_def.?;
            const tidx = try type_ns.register(alloc, td.id);
            if (td.sub_type.is_final
                && td.sub_type.super_type == null
                && td.sub_type.composite.kind == CompositeTypeKind.Func)
            {
                try known_funcs.append(alloc, FuncTypeEntry { type_idx: tidx, field_idx: i });
            }
        } else if (f.kind == ModuleFieldKind.Rec) {
            const rec = &f.rec_group.?;
            let j: usize = 0;
            while (j < rec.types.items.len) {
                * = try type_ns.register(alloc, rec.types.items[j].id);
                j += 1;
            }
        }
        i += 1;
    }

    // 2b. Expand inline TypeUse on imports, funcs, tags, and instructions inside expressions.
    let synth_types = std.ArrayListUnmanaged(ModuleField).empty;
    errdefer {
        let k: usize = 0;
        while (k < synth_types.items.len) {
            synth_types.items[k].deinit(alloc);
            k += 1;
        }
        synth_types.deinit(alloc);
    }

    let idx: usize = 0;
    while (idx < fields.items.len) {
        let f = &fields.items[idx];
        switch (f.kind) {
            ModuleFieldKind.Import => {
                let imp = &f.import_item.?;
                if (imp.item.kind == ExportKind.Func) {
                    try ensureTypeUseIndex(alloc, &imp.item.func_ty, imp.span, fields, &synth_types, &known_funcs, type_ns);
                } else if (imp.item.kind == ExportKind.Tag) {
                    try ensureTypeUseIndex(alloc, &imp.item.tag_ty.ty, imp.span, fields, &synth_types, &known_funcs, type_ns);
                }
            },
            ModuleFieldKind.Func => {
                let fn_item = &f.func.?;
                try ensureTypeUseIndex(alloc, &fn_item.ty, fn_item.span, fields, &synth_types, &known_funcs, type_ns);
                try expandExprTypes(alloc, &fn_item.expr, fields, &synth_types, &known_funcs, type_ns);
            },
            ModuleFieldKind.Tag => {
                let tg = &f.tag.?;
                try ensureTypeUseIndex(alloc, &tg.ty.ty, tg.span, fields, &synth_types, &known_funcs, type_ns);
            },
            ModuleFieldKind.Global => {
                try expandExprTypes(alloc, &f.global.?.init_expr, fields, &synth_types, &known_funcs, type_ns);
            },
            else => {},
        }
        idx += 1;
    }

    // Append synthesized types to module fields.
    for (st of synth_types.items) {
        try fields.append(alloc, st);
    }
    synth_types.deinit(alloc);
}

fn expandExprTypes(
    alloc: std.mem.Allocator,
    expr: *Expression,
    fields: *const std.ArrayListUnmanaged(ModuleField),
    synth_types: *std.ArrayListUnmanaged(ModuleField),
    known_funcs: *std.ArrayListUnmanaged(FuncTypeEntry),
    type_ns: *Namespace,
): void! {
    let i: usize = 0;
    while (i < expr.instrs.items.len) {
        let inst = &expr.instrs.items[i];
        switch (inst.kind) {
            InstrKind.Block, InstrKind.Loop, InstrKind.If, InstrKind.TryTable => {
                // Only synthesize a type index for multi-value or parameterized blocks
                if (inst.block_type.ty.index == null) {
                    if (ft := inst.block_type.ty.inline_ty) {
                        if (ft.params.items.len > 0 || ft.results.items.len > 1) {
                            try ensureTypeUseIndex(alloc, &inst.block_type.ty, inst.span, fields, synth_types, known_funcs, type_ns);
                        }
                    }
                }
            },
            InstrKind.CallIndirect, InstrKind.ReturnCallIndirect => {
                try ensureTypeUseIndex(alloc, &inst.type_use, inst.span, fields, synth_types, known_funcs, type_ns);
            },
            else => {},
        }
        i += 1;
    }
}

fn ensureTypeUseIndex(
    alloc: std.mem.Allocator,
    tu: *TypeUse,
    span: Span,
    fields: *const std.ArrayListUnmanaged(ModuleField),
    synth_types: *std.ArrayListUnmanaged(ModuleField),
    known_funcs: *std.ArrayListUnmanaged(FuncTypeEntry),
    type_ns: *Namespace,
): void! {
    if (tu.index != null) return;

    let empty_ft = FuncType.init();
    const target_ft: *const FuncType = if (tu.inline_ty != null) &tu.inline_ty.? else &empty_ft;

    // Search existing explicit types
    for (entry of known_funcs.items) {
        const existing_ft = &fields.items[entry.field_idx].type_def.?.sub_type.composite.func;
        if (existing_ft.sigEql(target_ft)) {
            tu.index = Index.fromNum(entry.type_idx, span);
            return;
        }
    }

    // Search previously synthesized types
    let si: usize = 0;
    while (si < synth_types.items.len) {
        const s_ft = &synth_types.items[si].type_def.?.sub_type.composite.func;
        if (s_ft.sigEql(target_ft)) {
            const base_idx = type_ns.len() - @as(u32, @intCast(synth_types.items.len));
            tu.index = Index.fromNum(base_idx + @as(u32, @intCast(si)), span);
            return;
        }
        si += 1;
    }

    // Synthesize a new `(type (func ...))`
    let cloned = try target_ft.clone(alloc);
    const new_idx = try type_ns.register(alloc, null);
    const td = TypeDef {
        span: span,
        id: null,
        name: null,
        sub_type: SubType.finalComposite(CompositeType.fromFunc(cloned)),
    };
    try synth_types.append(alloc, ModuleField.fromType(td));
    tu.index = Index.fromNum(new_idx, span);
}

/// Pass 3: Registers all imports (first in each index space) and then all local definitions.
fn registerModuleNames(
    alloc: std.mem.Allocator,
    fields: *const std.ArrayListUnmanaged(ModuleField),
    names: *ResolvedNames,
    struct_fields: *std.ArrayListUnmanaged(StructFieldEntry),
): void! {
    // 3a. Register struct field names from types & rec groups.
    let type_cursor: u32 = 0;
    for (f of fields.items) {
        if (f.kind == ModuleFieldKind.Type) {
            const td = &f.type_def.?;
            if (td.sub_type.composite.kind == CompositeTypeKind.Struct) {
                let fi: u32 = 0;
                for (fld of td.sub_type.composite.struct_ty.fields.items) {
                    if (fid := fld.id) {
                        try struct_fields.append(alloc, StructFieldEntry {
                            type_idx: type_cursor,
                            field_id: fid,
                            field_idx: fi,
                        });
                    }
                    fi += 1;
                }
            }
            type_cursor += 1;
        } else if (f.kind == ModuleFieldKind.Rec) {
            for (td of f.rec_group.?.types.items) {
                if (td.sub_type.composite.kind == CompositeTypeKind.Struct) {
                    let fi: u32 = 0;
                    for (fld of td.sub_type.composite.struct_ty.fields.items) {
                        if (fid := fld.id) {
                            try struct_fields.append(alloc, StructFieldEntry {
                                type_idx: type_cursor,
                                field_id: fid,
                                field_idx: fi,
                            });
                        }
                        fi += 1;
                    }
                }
                type_cursor += 1;
            }
        }
    }

    // 3b. Register all imports first (WebAssembly index spaces order imports before local defs).
    for (f of fields.items) {
        if (f.kind == ModuleFieldKind.Import) {
            const imp = &f.import_item.?;
            switch (imp.item.kind) {
                ExportKind.Func => { * = try names.funcs.register(alloc, imp.item.id); },
                ExportKind.Table => { * = try names.tables.register(alloc, imp.item.id); },
                ExportKind.Memory => { * = try names.memories.register(alloc, imp.item.id); },
                ExportKind.Global => { * = try names.globals.register(alloc, imp.item.id); },
                ExportKind.Tag => { * = try names.tags.register(alloc, imp.item.id); },
            }
        }
    }

    // 3c. Register all local definitions.
    for (f of fields.items) {
        switch (f.kind) {
            ModuleFieldKind.Func => { * = try names.funcs.register(alloc, f.func.?.id); },
            ModuleFieldKind.Table => { * = try names.tables.register(alloc, f.table.?.id); },
            ModuleFieldKind.Memory => { * = try names.memories.register(alloc, f.memory.?.id); },
            ModuleFieldKind.Global => { * = try names.globals.register(alloc, f.global.?.id); },
            ModuleFieldKind.Tag => { * = try names.tags.register(alloc, f.tag.?.id); },
            ModuleFieldKind.Elem => { * = try names.elems.register(alloc, f.elem.?.id); },
            ModuleFieldKind.Data => { * = try names.datas.register(alloc, f.data.?.id); },
            else => {},
        }
    }
}

/// Pass 4: Resolves every symbolic `$id` in every field and expression to a concrete numeric `u32`.
fn resolveAllFields(
    alloc: std.mem.Allocator,
    fields: *std.ArrayListUnmanaged(ModuleField),
    names: *const ResolvedNames,
    struct_fields: *const std.ArrayListUnmanaged(StructFieldEntry),
): void! {
    let i: usize = 0;
    while (i < fields.items.len) {
        let f = &fields.items[i];
        switch (f.kind) {
            ModuleFieldKind.Type => try resolveTypeDef(&f.type_def.?, names),
            ModuleFieldKind.Rec => {
                let rec = &f.rec_group.?;
                let j: usize = 0;
                while (j < rec.types.items.len) {
                    try resolveTypeDef(&rec.types.items[j], names);
                    j += 1;
                }
            },
            ModuleFieldKind.Import => {
                let imp = &f.import_item.?;
                switch (imp.item.kind) {
                    ExportKind.Func => try resolveTypeUse(&imp.item.func_ty, names),
                    ExportKind.Table => try resolveRefType(&imp.item.table_ty.elem, names),
                    ExportKind.Global => try resolveValType(&imp.item.global_ty.ty, names),
                    ExportKind.Tag => try resolveTypeUse(&imp.item.tag_ty.ty, names),
                    ExportKind.Memory => {},
                }
            },
            ModuleFieldKind.Func => {
                let fn_item = &f.func.?;
                try resolveTypeUse(&fn_item.ty, names);

                // Build per-function local namespace: params first, then locals
                let local_ns = Namespace.init("local");
                defer local_ns.deinit(alloc);

                if (fn_item.ty.inline_ty != null) {
                    for (param of fn_item.ty.inline_ty.?.params.items) {
                        * = try local_ns.register(alloc, param.id);
                    }
                } else if (tidx := fn_item.ty.index) {
                    // Inherit parameter count from referenced type if no inline params
                    const num = try tidx.unwrapNum();
                    const pcnt = countFuncTypeParams(fields, num);
                    let pi: u32 = 0;
                    while (pi < pcnt) {
                        * = try local_ns.register(alloc, null);
                        pi += 1;
                    }
                }

                let li: usize = 0;
                while (li < fn_item.locals.items.len) {
                    try resolveValType(&fn_item.locals.items[li].ty, names);
                    * = try local_ns.register(alloc, fn_item.locals.items[li].id);
                    li += 1;
                }

                try resolveExpression(alloc, &fn_item.expr, names, &local_ns, struct_fields);
            },
            ModuleFieldKind.Table => {
                let tbl = &f.table.?;
                try resolveRefType(&tbl.ty.elem, names);
                if (tbl.init_expr != null) {
                    let empty_locals = Namespace.init("local");
                    defer empty_locals.deinit(alloc);
                    try resolveExpression(alloc, &tbl.init_expr.?, names, &empty_locals, struct_fields);
                }
            },
            ModuleFieldKind.Global => {
                let g = &f.global.?;
                try resolveValType(&g.ty.ty, names);
                let empty_locals = Namespace.init("local");
                defer empty_locals.deinit(alloc);
                try resolveExpression(alloc, &g.init_expr, names, &empty_locals, struct_fields);
            },
            ModuleFieldKind.Export => {
                let exp = &f.export_item.?;
                switch (exp.kind) {
                    ExportKind.Func => { * = try names.funcs.resolve(&exp.item); },
                    ExportKind.Table => { * = try names.tables.resolve(&exp.item); },
                    ExportKind.Memory => { * = try names.memories.resolve(&exp.item); },
                    ExportKind.Global => { * = try names.globals.resolve(&exp.item); },
                    ExportKind.Tag => { * = try names.tags.resolve(&exp.item); },
                }
            },
            ModuleFieldKind.Start => {
                * = try names.funcs.resolve(&f.start.?.func);
            },
            ModuleFieldKind.Elem => {
                let el = &f.elem.?;
                let empty_locals = Namespace.init("local");
                defer empty_locals.deinit(alloc);
                if (el.kind == ElemKind.Active) {
                    * = try names.tables.resolve(&el.table);
                    try resolveExpression(alloc, &el.offset, names, &empty_locals, struct_fields);
                }
                try resolveRefType(&el.payload.elem_ty, names);
                if (el.payload.kind == ElemPayloadKind.Indices) {
                    let k: usize = 0;
                    while (k < el.payload.indices.items.len) {
                        * = try names.funcs.resolve(&el.payload.indices.items[k]);
                        k += 1;
                    }
                } else {
                    let k: usize = 0;
                    while (k < el.payload.exprs.items.len) {
                        try resolveExpression(alloc, &el.payload.exprs.items[k], names, &empty_locals, struct_fields);
                        k += 1;
                    }
                }
            },
            ModuleFieldKind.Data => {
                let d = &f.data.?;
                if (d.kind == DataKind.Active) {
                    * = try names.memories.resolve(&d.memory);
                    let empty_locals = Namespace.init("local");
                    defer empty_locals.deinit(alloc);
                    try resolveExpression(alloc, &d.offset, names, &empty_locals, struct_fields);
                }
            },
            ModuleFieldKind.Tag => {
                try resolveTypeUse(&f.tag.?.ty.ty, names);
            },
            else => {},
        }
        i += 1;
    }
}

fn countFuncTypeParams(fields: *const std.ArrayListUnmanaged(ModuleField), target_type: u32): u32 {
    let cur: u32 = 0;
    for (f of fields.items) {
        if (f.kind == ModuleFieldKind.Type) {
            if (cur == target_type) {
                const td = &f.type_def.?;
                if (td.sub_type.composite.kind == CompositeTypeKind.Func) {
                    return @as(u32, @intCast(td.sub_type.composite.func.params.items.len));
                }
                return 0;
            }
            cur += 1;
        } else if (f.kind == ModuleFieldKind.Rec) {
            for (td of f.rec_group.?.types.items) {
                if (cur == target_type) {
                    if (td.sub_type.composite.kind == CompositeTypeKind.Func) {
                        return @as(u32, @intCast(td.sub_type.composite.func.params.items.len));
                    }
                    return 0;
                }
                cur += 1;
            }
        }
    }
    return 0;
}

fn resolveHeapType(ht: *HeapType, names: *const ResolvedNames): void! {
    if (ht.kind == HeapTypeKind.Concrete || ht.kind == HeapTypeKind.Exact) {
        * = try names.types.resolve(&ht.index);
    }
}

fn resolveRefType(rt: *RefType, names: *const ResolvedNames): void! {
    try resolveHeapType(&rt.heap, names);
}

fn resolveValType(vt: *ValType, names: *const ResolvedNames): void! {
    if (vt.kind == ValTypeKind.Ref) {
        try resolveRefType(&vt.ref_type, names);
    }
}

fn resolveStorageType(st: *StorageType, names: *const ResolvedNames): void! {
    if (st.kind == StorageTypeKind.Val) {
        try resolveValType(&st.val, names);
    }
}

fn resolveFuncType(ft: *FuncType, names: *const ResolvedNames): void! {
    let i: usize = 0;
    while (i < ft.params.items.len) {
        try resolveValType(&ft.params.items[i].val_type, names);
        i += 1;
    }
    let j: usize = 0;
    while (j < ft.results.items.len) {
        try resolveValType(&ft.results.items[j], names);
        j += 1;
    }
}

fn resolveTypeUse(tu: *TypeUse, names: *const ResolvedNames): void! {
    if (tu.index != null) {
        * = try names.types.resolve(&tu.index.?);
    }
    if (tu.inline_ty != null) {
        try resolveFuncType(&tu.inline_ty.?, names);
    }
}

fn resolveTypeDef(td: *TypeDef, names: *const ResolvedNames): void! {
    if (td.sub_type.super_type != null) {
        * = try names.types.resolve(&td.sub_type.super_type.?);
    }
    let comp = &td.sub_type.composite;
    switch (comp.kind) {
        CompositeTypeKind.Func => try resolveFuncType(&comp.func, names),
        CompositeTypeKind.Struct => {
            let i: usize = 0;
            while (i < comp.struct_ty.fields.items.len) {
                try resolveStorageType(&comp.struct_ty.fields.items[i].storage, names);
                i += 1;
            }
        },
        CompositeTypeKind.Array => {
            try resolveStorageType(&comp.array_ty.field.storage, names);
        },
        CompositeTypeKind.Cont => {
            * = try names.types.resolve(&comp.cont_ty.func_type);
        },
    }
}

fn resolveStructFieldIdx(
    type_idx: u32,
    field_idx: *Index,
    struct_fields: *const std.ArrayListUnmanaged(StructFieldEntry),
): void! {
    if (field_idx.kind == IndexKind.Num) return;
    for (entry of struct_fields.items) {
        if (entry.type_idx == type_idx && entry.field_id.eql(field_idx.id)) {
            field_idx.resolveTo(entry.field_idx);
            return;
        }
    }
    return error.UnknownName;
}

fn resolveExpression(
    alloc: std.mem.Allocator,
    expr: *Expression,
    names: *const ResolvedNames,
    local_ns: *const Namespace,
    struct_fields: *const std.ArrayListUnmanaged(StructFieldEntry),
): void! {
    let labels = LabelStack.init();
    defer labels.deinit(alloc);

    let i: usize = 0;
    while (i < expr.instrs.items.len) {
        let inst = &expr.instrs.items[i];
        switch (inst.kind) {
            InstrKind.Block, InstrKind.Loop, InstrKind.If => {
                try resolveTypeUse(&inst.block_type.ty, names);
                try labels.push(alloc, inst.block_type.label);
            },
            InstrKind.TryTable => {
                try resolveTypeUse(&inst.block_type.ty, names);
                let c: usize = 0;
                while (c < inst.catches.items.len) {
                    const ck = inst.catches.items[c].kind;
                    if (ck == CatchKind.Catch || ck == CatchKind.CatchRef) {
                        * = try names.tags.resolve(&inst.catches.items[c].tag);
                    }
                    * = try labels.resolve(&inst.catches.items[c].label);
                    c += 1;
                }
                try labels.push(alloc, inst.block_type.label);
            },
            InstrKind.End => {
                labels.pop();
            },
            InstrKind.Br, InstrKind.BrIf, InstrKind.BrOnNull, InstrKind.BrOnNonNull => {
                * = try labels.resolve(&inst.idx1);
            },
            InstrKind.BrTable => {
                let k: usize = 0;
                while (k < inst.br_targets.items.len) {
                    * = try labels.resolve(&inst.br_targets.items[k]);
                    k += 1;
                }
            },
            InstrKind.Call, InstrKind.ReturnCall, InstrKind.RefFunc => {
                * = try names.funcs.resolve(&inst.idx1);
            },
            InstrKind.CallIndirect, InstrKind.ReturnCallIndirect => {
                * = try names.tables.resolve(&inst.idx1);
                try resolveTypeUse(&inst.type_use, names);
            },
            InstrKind.CallRef, InstrKind.ReturnCallRef => {
                * = try names.types.resolve(&inst.idx1);
            },
            InstrKind.Throw => {
                * = try names.tags.resolve(&inst.idx1);
            },
            InstrKind.SelectTyped => {
                let k: usize = 0;
                while (k < inst.select_types.items.len) {
                    try resolveValType(&inst.select_types.items[k], names);
                    k += 1;
                }
            },
            InstrKind.LocalGet, InstrKind.LocalSet, InstrKind.LocalTee => {
                * = try local_ns.resolve(&inst.idx1);
            },
            InstrKind.GlobalGet, InstrKind.GlobalSet => {
                * = try names.globals.resolve(&inst.idx1);
            },
            InstrKind.TableGet, InstrKind.TableSet, InstrKind.TableGrow, InstrKind.TableSize, InstrKind.TableFill => {
                * = try names.tables.resolve(&inst.idx1);
            },
            InstrKind.MemOp, InstrKind.PrefixedMemArg, InstrKind.SimdMemLane => {
                * = try names.memories.resolve(&inst.mem_arg.memory);
            },
            InstrKind.MemorySize, InstrKind.MemoryGrow, InstrKind.MemoryFill => {
                * = try names.memories.resolve(&inst.idx1);
            },
            InstrKind.MemoryCopy => {
                * = try names.memories.resolve(&inst.idx1);
                * = try names.memories.resolve(&inst.idx2);
            },
            InstrKind.MemoryInit => {
                * = try names.datas.resolve(&inst.idx1);
                * = try names.memories.resolve(&inst.idx2);
            },
            InstrKind.DataDrop => {
                * = try names.datas.resolve(&inst.idx1);
            },
            InstrKind.TableInit => {
                * = try names.elems.resolve(&inst.idx1);
                * = try names.tables.resolve(&inst.idx2);
            },
            InstrKind.ElemDrop => {
                * = try names.elems.resolve(&inst.idx1);
            },
            InstrKind.TableCopy => {
                * = try names.tables.resolve(&inst.idx1);
                * = try names.tables.resolve(&inst.idx2);
            },
            InstrKind.RefNull => {
                try resolveHeapType(&inst.heap_type, names);
            },
            InstrKind.GcTypeOp, InstrKind.GcArrayNewFixed => {
                * = try names.types.resolve(&inst.idx1);
            },
            InstrKind.GcStructField => {
                const tidx = try names.types.resolve(&inst.idx1);
                try resolveStructFieldIdx(tidx, &inst.idx2, struct_fields);
            },
            InstrKind.GcArrayNewData, InstrKind.GcArrayInitData => {
                * = try names.types.resolve(&inst.idx1);
                * = try names.datas.resolve(&inst.idx2);
            },
            InstrKind.GcArrayNewElem, InstrKind.GcArrayInitElem => {
                * = try names.types.resolve(&inst.idx1);
                * = try names.elems.resolve(&inst.idx2);
            },
            InstrKind.GcArrayCopy => {
                * = try names.types.resolve(&inst.idx1);
                * = try names.types.resolve(&inst.idx2);
            },
            InstrKind.GcRefTest, InstrKind.GcRefCast => {
                try resolveRefType(&inst.ref_type, names);
            },
            InstrKind.GcBrOnCast => {
                * = try labels.resolve(&inst.br_on_cast.label);
                try resolveRefType(&inst.br_on_cast.from_type, names);
                try resolveRefType(&inst.br_on_cast.to_type, names);
            },
            else => {},
        }
        i += 1;
    }
}
