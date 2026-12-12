// Human-readable formatting and pretty-printing utilities for regalloc2 types, errors, and outputs.
// Ported from `Display`/`Debug` impls across `lib.rs`, `checker.rs`, `ion/dump.rs`, and `fastalloc/mod.rs`.

const std = @import("std");
import { Block, Inst } from "./entity_index.cp";
import {
    Allocation,
    AllocationKind,
    Edit,
    Function,
    InstOrEdit,
    InstPosition,
    IonStats,
    MachineEnv,
    Operand,
    OperandConstraint,
    OperandKind,
    OperandPos,
    Output,
    PReg,
    PRegSet,
    ProgPoint,
    RegAllocError,
    RegAllocErrorKind,
    RegClass,
    SpillSlot,
    VReg,
} from "./types.cp";
import { CheckerError, CheckerErrorKind, CheckerErrors } from "./checker.cp";

pub fn formatPReg(preg: PReg, writer: anytype): !void {
    if (preg.isInvalid()) {
        try writer.writeAll("pINVALID");
        return;
    }
    try writer.print("p{d}{s}", .{ preg.hwEnc(), preg.regClass().shortName() });
}

pub fn formatPRegSet(set: PRegSet, writer: anytype): !void {
    try writer.writeAll("{");
    let it = set.iter();
    let first = true;
    while (preg := it.next()) {
        if (!first) {
            try writer.writeAll(", ");
        }
        first = false;
        try formatPReg(preg, writer);
    }
    try writer.writeAll("}");
}

pub fn formatVReg(vr: VReg, writer: anytype): !void {
    if (vr.isInvalid()) {
        try writer.writeAll("vINVALID");
        return;
    }
    try writer.print("v{d}{s}", .{ vr.vreg(), vr.regClass().shortName() });
}

pub fn formatSpillSlot(slot: SpillSlot, writer: anytype): !void {
    if (slot.isInvalid()) {
        try writer.writeAll("stackINVALID");
        return;
    }
    try writer.print("stack{d}", .{ slot.index() });
}

pub fn formatAllocation(a: Allocation, writer: anytype): !void {
    switch (a.kind()) {
        .None => try writer.writeAll("none"),
        .Reg => try formatPReg(a.asReg().?, writer),
        .Stack => try formatSpillSlot(a.asStack().?, writer),
    }
}

pub fn formatOperandConstraint(c: OperandConstraint, writer: anytype): !void {
    switch (c) {
        .Any => try writer.writeAll("any"),
        .Reg => try writer.writeAll("reg"),
        .Stack => try writer.writeAll("stack"),
        .FixedReg => |preg| {
            try writer.writeAll("fixed(");
            try formatPReg(preg, writer);
            try writer.writeAll(")");
        },
        .Reuse => |idx| try writer.print("reuse({d})", .{ idx }),
        .Limit => |max| try writer.print("limit(0..={d})", .{ max - 1 }),
    }
}

pub fn formatOperand(op: Operand, writer: anytype): !void {
    if (preg := op.asFixedNonallocatable()) {
        try writer.writeAll("Fixed: ");
        try formatPReg(preg, writer);
        return;
    }
    const kind_str: []const u8 = if (op.kind() == OperandKind.Def) "Def" else "Use";
    const is_default_pos = (op.kind() == OperandKind.Def and op.pos() == OperandPos.Late) or
        (op.kind() == OperandKind.Use and op.pos() == OperandPos.Early);
    if (is_default_pos) {
        try writer.print("{s}: ", .{ kind_str });
    } else {
        const pos_str: []const u8 = if (op.pos() == OperandPos.Early) "Early" else "Late";
        try writer.print("{s}@{s}: ", .{ kind_str, pos_str });
    }
    try formatVReg(op.vreg(), writer);
    try writer.writeAll(" ");
    try formatOperandConstraint(op.constraint(), writer);
}

pub fn formatProgPoint(pp: ProgPoint, writer: anytype): !void {
    const pos_str: []const u8 = if (pp.pos() == InstPosition.Before) "pre" else "post";
    try writer.print("progpoint{d}-{s}", .{ pp.inst().index(), pos_str });
}

pub fn formatEdit(edit: Edit, writer: anytype): !void {
    try writer.writeAll("move ");
    try formatAllocation(edit.src, writer);
    try writer.writeAll(" -> ");
    try formatAllocation(edit.dst, writer);
}

pub fn formatRegAllocError(err: RegAllocError, writer: anytype): !void {
    switch (err.kind) {
        .None => try writer.writeAll("Ok"),
        .CritEdge => try writer.print("CritEdge(block{d} -> block{d})", .{ err.block_a.index(), err.block_b.index() }),
        .SSA => try writer.print("SSA(v{d} at inst{d})", .{ err.vreg.vreg(), err.inst.raw }),
        .BB => try writer.print("BB(block{d})", .{ err.block_a.raw }),
        .Branch => try writer.print("Branch(inst{d})", .{ err.inst.raw }),
        .EntryLivein => try writer.writeAll("EntryLivein"),
        .DisallowedBranchArg => try writer.print("DisallowedBranchArg(inst{d})", .{ err.inst.raw }),
        .TooManyLiveRegs => try writer.writeAll("TooManyLiveRegs"),
        .TooManyOperands => try writer.writeAll("TooManyOperands"),
        .OutOfMemory => try writer.writeAll("OutOfMemory"),
    }
}

pub fn formatCheckerError(err: CheckerError, writer: anytype): !void {
    switch (err.kind) {
        .MissingAllocation => {
            try writer.print("MissingAllocation at inst{d} (", .{ err.inst.raw });
            try formatOperand(err.op, writer);
            try writer.writeAll(")");
        },
        .UnknownValueInAllocation => {
            try writer.print("UnknownValueInAllocation at inst{d} (", .{ err.inst.raw });
            try formatOperand(err.op, writer);
            try writer.writeAll(" in ");
            try formatAllocation(err.alloc, writer);
            try writer.writeAll(")");
        },
        .ConflictedValueInAllocation => {
            try writer.print("ConflictedValueInAllocation at inst{d}", .{ err.inst.raw });
        },
        .IncorrectValuesInAllocation => {
            try writer.print("IncorrectValuesInAllocation at inst{d} (", .{ err.inst.raw });
            try formatOperand(err.op, writer);
            try writer.writeAll(" in ");
            try formatAllocation(err.alloc, writer);
            try writer.writeAll(")");
        },
        .ConstraintViolated => {
            try writer.print("ConstraintViolated at inst{d}", .{ err.inst.raw });
        },
        .AllocationIsNotReg => {
            try writer.print("AllocationIsNotReg at inst{d} (", .{ err.inst.raw });
            try formatAllocation(err.alloc, writer);
            try writer.writeAll(")");
        },
        .AllocationIsNotFixedReg => {
            try writer.print("AllocationIsNotFixedReg at inst{d} (", .{ err.inst.raw });
            try formatAllocation(err.alloc, writer);
            try writer.writeAll(")");
        },
        .AllocationIsNotReuse => {
            try writer.print("AllocationIsNotReuse at inst{d} (got ", .{ err.inst.raw });
            try formatAllocation(err.alloc, writer);
            try writer.writeAll(", expected ");
            try formatAllocation(err.expected_alloc, writer);
            try writer.writeAll(")");
        },
        .AllocationIsNotStack => {
            try writer.print("AllocationIsNotStack at inst{d} (", .{ err.inst.raw });
            try formatAllocation(err.alloc, writer);
            try writer.writeAll(")");
        },
        .StackToStackMove => {
            try writer.writeAll("StackToStackMove(");
            try formatAllocation(err.src_alloc, writer);
            try writer.writeAll(" -> ");
            try formatAllocation(err.dst_alloc, writer);
            try writer.writeAll(")");
        },
        .AllocationOutsideLimit => {
            try writer.print("AllocationOutsideLimit at inst{d} (limit {d})", .{ err.inst.raw, err.limit_max });
        },
    }
}

/// Pretty-print an allocated function with interleaved edits and operand allocations.
pub fn formatAllocatedFunction(func: Function, out: *const Output, writer: anytype): !void {
    try writer.print("=== REGALLOC OUTPUT (spillslots={d}, edits={d}) ===\n", .{
        out.num_spillslots,
        out.edits.items.len,
    });
    let bi: usize = 0;
    while (bi < func.numBlocks()) : (bi += 1) {
        const blk = Block.new(bi);
        try writer.print("block{d}(", .{ bi });
        const params = func.blockParams(blk);
        let pi: usize = 0;
        while (pi < params.len) : (pi += 1) {
            if (pi > 0) try writer.writeAll(", ");
            try formatVReg(params[pi], writer);
        }
        try writer.writeAll("):\n");

        let it = out.blockInstsAndEdits(func, blk);
        while (item := it.next()) {
            switch (item) {
                .Edit => |edit| {
                    try writer.writeAll("    [edit] ");
                    try formatEdit(edit, writer);
                    try writer.writeAll("\n");
                },
                .Inst => |inst| {
                    const opname: []const u8 = if (func.isBranch(inst))
                        "br"
                    else if (func.isRet(inst))
                        "ret"
                    else
                        "op";
                    try writer.print("  inst{d}: {s}", .{ inst.index(), opname });
                    const ops = func.instOperands(inst);
                    const allocs = out.instAllocs(inst);
                    let oi: usize = 0;
                    while (oi < ops.len) : (oi += 1) {
                        try writer.writeAll(" ");
                        try formatOperand(ops[oi], writer);
                        if (oi < allocs.len) {
                            try writer.writeAll(" [");
                            try formatAllocation(allocs[oi], writer);
                            try writer.writeAll("]");
                        }
                    }
                    const clobbers = func.instClobbers(inst);
                    if (!clobbers.isAllEmpty()) {
                        try writer.writeAll(" clobbers=");
                        try formatPRegSet(clobbers, writer);
                    }
                    try writer.writeAll("\n");
                },
            }
        }
    }
}

pub fn formatIonStats(stats: IonStats, writer: anytype): !void {
    try writer.print(
        "IonStats(livein_iters={d}, init_lrs={d}, merged_bundles={d}, proc_bundles={d}, evicts={d}, splits={d}, spill_bundles={d}, edits={d})",
        .{
            stats.livein_iterations,
            stats.initial_liverange_count,
            stats.merged_bundle_count,
            stats.process_bundle_count,
            stats.evict_bundle_count,
            stats.splits,
            stats.spill_bundle_count,
            stats.edits_count,
        },
    );
}
