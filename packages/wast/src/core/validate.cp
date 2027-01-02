// Core WebAssembly Module AST structural & index-bounds validator.
// Validates resolved Core WAT modules prior to binary encoding or during static analysis.

import { Span } from "../error.cp";
import { Index, IndexKind } from "../token.cp";
import { Limits } from "./types.cp";
import { Instruction, InstrKind, Expression } from "./expr.cp";
import { ExportKind } from "./import_export.cp";
import { ElemKind, ElemPayloadKind } from "./table.cp";
import { DataKind } from "./memory.cp";
import { Module, ModuleKind, ModuleFieldKind } from "./module.cp";

const std = @import("std");

import { ManagedVec } from "cap:col";

/// Severity of a validation finding.
pub enum IssueSeverity {
    Error,
    Warning,
}

/// A single validation issue recorded by `ModuleValidator`.
pub struct ValidationIssue {
    pub severity: IssueSeverity,
    pub span: Span,
    pub message: []const u8,
}

/// Aggregated validation report for a Core WebAssembly `Module`.
pub struct ValidationReport {
    pub issues: ManagedVec<ValidationIssue>,
    pub type_count: u32,
    pub func_count: u32,
    pub table_count: u32,
    pub memory_count: u32,
    pub global_count: u32,
    pub tag_count: u32,
    pub elem_count: u32,
    pub data_count: u32,
    pub export_count: u32,
    pub start_count: u32,

    pub static fn init(): ValidationReport {
        return ValidationReport {
            issues: ManagedVec<ValidationIssue>.init(std.heap.page_allocator),
            type_count: 0,
            func_count: 0,
            table_count: 0,
            memory_count: 0,
            global_count: 0,
            tag_count: 0,
            elem_count: 0,
            data_count: 0,
            export_count: 0,
            start_count: 0,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.issues.deinit();
    }

    pub fn isOk(): bool {
        for (iss of _.issues.items) {
            if (iss.severity == IssueSeverity.Error) return false;
        }
        return true;
    }

    pub fn errorCount(): usize {
        let cnt: usize = 0;
        for (iss of _.issues.items) {
            if (iss.severity == IssueSeverity.Error) cnt += 1;
        }
        return cnt;
    }

    pub fn addError(*_, alloc: std.mem.Allocator, span: Span, msg: []const u8): void! {
        if (_.issues.buf.len == 0) _.issues.alloc = alloc;
        try _.issues.push(ValidationIssue {
            severity: IssueSeverity.Error,
            span: span,
            message: msg,
        });
    }

    pub fn addWarning(*_, alloc: std.mem.Allocator, span: Span, msg: []const u8): void! {
        if (_.issues.buf.len == 0) _.issues.alloc = alloc;
        try _.issues.push(ValidationIssue {
            severity: IssueSeverity.Warning,
            span: span,
            message: msg,
        });
    }
}

/// Validates a resolved Core WebAssembly `Module` for index bounds, duplicate exports,
/// valid limits, multiple start sections, constant expression legality, and block nesting balance.
pub fn validateCoreModule(alloc: std.mem.Allocator, module: *const Module): ValidationReport! {
    let rep = ValidationReport.init();
    errdefer rep.deinit(alloc);

    if (module.kind == ModuleKind.Binary) return rep;

    // Pass 1: Count index space sizes
    for (f of module.fields.items) {
        switch (f.kind) {
            ModuleFieldKind.Type => rep.type_count += 1,
            ModuleFieldKind.Rec => rep.type_count += @as(u32, @intCast(f.rec_group.?.types.items.len)),
            ModuleFieldKind.Import => {
                switch (f.import_item.?.item.kind) {
                    ExportKind.Func => rep.func_count += 1,
                    ExportKind.Table => rep.table_count += 1,
                    ExportKind.Memory => rep.memory_count += 1,
                    ExportKind.Global => rep.global_count += 1,
                    ExportKind.Tag => rep.tag_count += 1,
                }
            },
            ModuleFieldKind.Func => rep.func_count += 1,
            ModuleFieldKind.Table => rep.table_count += 1,
            ModuleFieldKind.Memory => rep.memory_count += 1,
            ModuleFieldKind.Global => rep.global_count += 1,
            ModuleFieldKind.Tag => rep.tag_count += 1,
            ModuleFieldKind.Elem => rep.elem_count += 1,
            ModuleFieldKind.Data => rep.data_count += 1,
            ModuleFieldKind.Export => rep.export_count += 1,
            ModuleFieldKind.Start => rep.start_count += 1,
            else => {},
        }
    }

    if (rep.start_count > 1) {
        try rep.addError(alloc, module.span, "module cannot have more than one start section");
    }

    // Pass 2: Check duplicate export names and field-level invariants
    let seen_exports = ManagedVec<[]const u8>.init(alloc);

    for (f of module.fields.items) {
        switch (f.kind) {
            ModuleFieldKind.Import => {
                const imp = &f.import_item.?;
                switch (imp.item.kind) {
                    ExportKind.Func => try checkOptIdx(alloc, &rep, imp.item.func_ty.index, rep.type_count, imp.span, "import func type index out of bounds"),
                    ExportKind.Table => try checkLimits(alloc, &rep, imp.item.table_ty.limits, imp.span, false),
                    ExportKind.Memory => try checkLimits(alloc, &rep, imp.item.memory_ty.limits, imp.span, true),
                    ExportKind.Tag => try checkOptIdx(alloc, &rep, imp.item.tag_ty.ty.index, rep.type_count, imp.span, "import tag type index out of bounds"),
                    ExportKind.Global => {},
                }
            },
            ModuleFieldKind.Func => {
                const fn_item = &f.func.?;
                try checkOptIdx(alloc, &rep, fn_item.ty.index, rep.type_count, fn_item.span, "func type index out of bounds");
                try validateExpression(alloc, &rep, &fn_item.expr, false);
            },
            ModuleFieldKind.Table => {
                const tbl = &f.table.?;
                try checkLimits(alloc, &rep, tbl.ty.limits, tbl.span, false);
                if (tbl.init_expr != null) {
                    try validateExpression(alloc, &rep, &tbl.init_expr.?, true);
                }
            },
            ModuleFieldKind.Memory => {
                const mem = &f.memory.?;
                try checkLimits(alloc, &rep, mem.ty.limits, mem.span, true);
            },
            ModuleFieldKind.Global => {
                const g = &f.global.?;
                try validateExpression(alloc, &rep, &g.init_expr, true);
            },
            ModuleFieldKind.Export => {
                const exp = &f.export_item.?;
                for (prev of seen_exports.items) {
                    if (std.mem.eql(u8, prev, exp.name)) {
                        try rep.addError(alloc, exp.span, "duplicate export name");
                        break;
                    }
                }
                try seen_exports.push(exp.name);
                const limit = switch (exp.kind) {
                    ExportKind.Func => rep.func_count,
                    ExportKind.Table => rep.table_count,
                    ExportKind.Memory => rep.memory_count,
                    ExportKind.Global => rep.global_count,
                    ExportKind.Tag => rep.tag_count,
                };
                try checkIdx(alloc, &rep, exp.item, limit, exp.span, "export target index out of bounds");
            },
            ModuleFieldKind.Start => {
                try checkIdx(alloc, &rep, f.start.?.func, rep.func_count, f.start.?.span, "start function index out of bounds");
            },
            ModuleFieldKind.Elem => {
                const el = &f.elem.?;
                if (el.kind == ElemKind.Active) {
                    try checkIdx(alloc, &rep, el.table, rep.table_count, el.span, "elem table index out of bounds");
                    try validateExpression(alloc, &rep, &el.offset, true);
                }
                if (el.payload.kind == ElemPayloadKind.Indices) {
                    for (idx of el.payload.indices.items) {
                        try checkIdx(alloc, &rep, idx, rep.func_count, el.span, "elem func index out of bounds");
                    }
                }
            },
            ModuleFieldKind.Data => {
                const d = &f.data.?;
                if (d.kind == DataKind.Active) {
                    try checkIdx(alloc, &rep, d.memory, rep.memory_count, d.span, "data memory index out of bounds");
                    try validateExpression(alloc, &rep, &d.offset, true);
                }
            },
            ModuleFieldKind.Tag => {
                try checkOptIdx(alloc, &rep, f.tag.?.ty.ty.index, rep.type_count, f.tag.?.span, "tag type index out of bounds");
            },
            else => {},
        }
    }

    return rep;
}

fn checkIdx(
    alloc: std.mem.Allocator,
    rep: *ValidationReport,
    idx: Index,
    limit: u32,
    span: Span,
    msg: []const u8,
): void! {
    if (idx.kind != IndexKind.Num) {
        try rep.addError(alloc, span, "unresolved symbolic identifier");
        return;
    }
    if (idx.num >= limit) {
        try rep.addError(alloc, span, msg);
    }
}

fn checkOptIdx(
    alloc: std.mem.Allocator,
    rep: *ValidationReport,
    idx_opt: Index?,
    limit: u32,
    span: Span,
    msg: []const u8,
): void! {
    if (idx := idx_opt) {
        try checkIdx(alloc, rep, idx, limit, span, msg);
    } else {
        try rep.addError(alloc, span, "missing resolved type index");
    }
}

fn checkLimits(
    alloc: std.mem.Allocator,
    rep: *ValidationReport,
    lim: Limits,
    span: Span,
    is_memory: bool,
): void! {
    if (mx := lim.max) {
        if (lim.min > mx) {
            try rep.addError(alloc, span, "limits minimum must not exceed maximum");
        }
    }
    if (lim.shared && lim.max == null) {
        try rep.addError(alloc, span, "shared memory must declare a maximum size");
    }
    if (is_memory && !lim.is_64) {
        if (lim.min > 65536) {
            try rep.addError(alloc, span, "32-bit memory size exceeds 65536 pages (4GiB)");
        }
        if (mx := lim.max) {
            if (mx > 65536) {
                try rep.addError(alloc, span, "32-bit memory maximum exceeds 65536 pages (4GiB)");
            }
        }
    }
}

fn validateExpression(
    alloc: std.mem.Allocator,
    rep: *ValidationReport,
    expr: *const Expression,
    const_only: bool,
): void! {
    let block_depth: i32 = 0;

    for (inst of expr.instrs.items) {
        if (const_only) {
            const ok_const = switch (inst.kind) {
                InstrKind.I32Const, InstrKind.I64Const, InstrKind.F32Const, InstrKind.F64Const, InstrKind.SimdV128Const, InstrKind.GlobalGet, InstrKind.RefNull, InstrKind.RefFunc => true,
                InstrKind.SimpleOp => (inst.opcode == 0x6a || inst.opcode == 0x6b || inst.opcode == 0x6c || inst.opcode == 0x7c || inst.opcode == 0x7d || inst.opcode == 0x7e),
                InstrKind.GcTypeOp, InstrKind.GcArrayNewFixed, InstrKind.PrefixedSimple => true,
                else => false,
            };
            if (!ok_const) {
                try rep.addError(alloc, inst.span, "non-constant instruction inside constant expression");
            }
        }

        switch (inst.kind) {
            InstrKind.Block, InstrKind.Loop, InstrKind.If, InstrKind.TryTable => block_depth += 1,
            InstrKind.End => {
                block_depth -= 1;
                if (block_depth < 0) {
                    try rep.addError(alloc, inst.span, "unmatched 'end' instruction");
                }
            },
            InstrKind.Else => {
                if (block_depth <= 0) {
                    try rep.addError(alloc, inst.span, "unmatched 'else' instruction");
                }
            },
            InstrKind.Call, InstrKind.ReturnCall, InstrKind.RefFunc => {
                try checkIdx(alloc, rep, inst.idx1, rep.func_count, inst.span, "function index out of bounds");
            },
            InstrKind.GlobalGet, InstrKind.GlobalSet => {
                try checkIdx(alloc, rep, inst.idx1, rep.global_count, inst.span, "global index out of bounds");
            },
            InstrKind.TableGet, InstrKind.TableSet, InstrKind.TableGrow, InstrKind.TableSize, InstrKind.TableFill => {
                try checkIdx(alloc, rep, inst.idx1, rep.table_count, inst.span, "table index out of bounds");
            },
            InstrKind.MemorySize, InstrKind.MemoryGrow, InstrKind.MemoryFill => {
                try checkIdx(alloc, rep, inst.idx1, rep.memory_count, inst.span, "memory index out of bounds");
            },
            InstrKind.MemOp, InstrKind.PrefixedMemArg, InstrKind.SimdMemLane => {
                try checkIdx(alloc, rep, inst.mem_arg.memory, rep.memory_count, inst.span, "memory index out of bounds");
            },
            InstrKind.Throw => {
                try checkIdx(alloc, rep, inst.idx1, rep.tag_count, inst.span, "tag index out of bounds");
            },
            else => {},
        }
    }

    if (block_depth != 0) {
        try rep.addError(alloc, Span.zero(), "unclosed control-flow block in expression");
    }
}
