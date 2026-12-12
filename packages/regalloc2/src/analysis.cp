// Extended CFG, MachineEnv, and allocation output validation & analysis utilities for `regalloc2`.

const std = @import("std");
import { Block, Inst } from "./entity_index.cp";
import {
    Allocation,
    AllocationKind,
    Function,
    MachineEnv,
    OperandConstraint,
    Output,
    PReg,
    PRegSet,
    ProgPoint,
    RegClass,
} from "./types.cp";
import { CFGInfo, CFGInfoCtx } from "./cfg.cp";
import { DomTree } from "./domtree.cp";

/// Result of validating a `MachineEnv` configuration.
pub enum MachineEnvValidationKind: u8 {
    Ok = 0,
    ScratchInPreferred = 1,
    ScratchInNonPreferred = 2,
    OverlapPreferredNonPreferred = 3,
    FixedStackSlotInAllocatable = 4,
    FixedStackSlotIsScratch = 5,
    WrongRegClassInBucket = 6,
}

pub struct MachineEnvValidation {
    pub kind: MachineEnvValidationKind = MachineEnvValidationKind.Ok,
    pub offending_reg: PReg = PReg.invalid(),
    pub reg_class: RegClass = RegClass.Int,

    pub fn isOk(): bool {
        return _.kind == MachineEnvValidationKind.Ok;
    }
}

/// Validate that a `MachineEnv` satisfies all regalloc2 invariants:
/// - preferred and non-preferred sets are disjoint and contain only registers of their class;
/// - dedicated scratch registers are not in preferred or non-preferred sets;
/// - fixed stack slots are not in allocatable or scratch registers.
pub fn validateMachineEnv(env: *const MachineEnv): MachineEnvValidation {
    let ci: usize = 0;
    while (ci < 3) : (ci += 1) {
        const rc = RegClass.fromIndex(ci);
        const pref = env.preferred_regs_by_class[ci];
        const non_pref = env.non_preferred_regs_by_class[ci];

        // Check class membership in preferred.
        let it_p = pref.iter();
        while (r := it_p.next()) {
            if (r.regClass() != rc) {
                return MachineEnvValidation {
                    kind: MachineEnvValidationKind.WrongRegClassInBucket,
                    offending_reg: r,
                    reg_class: rc,
                };
            }
        }

        // Check class membership in non-preferred.
        let it_np = non_pref.iter();
        while (r := it_np.next()) {
            if (r.regClass() != rc) {
                return MachineEnvValidation {
                    kind: MachineEnvValidationKind.WrongRegClassInBucket,
                    offending_reg: r,
                    reg_class: rc,
                };
            }
        }

        // Check disjointness of preferred and non-preferred.
        const overlap = pref.bitAnd(non_pref);
        if (!overlap.isAllEmpty()) {
            return MachineEnvValidation {
                kind: MachineEnvValidationKind.OverlapPreferredNonPreferred,
                offending_reg: overlap.maxPreg() orelse PReg.invalid(),
                reg_class: rc,
            };
        }

        // Check scratch register disjointness.
        if (sc := env.scratch_by_class[ci]) {
            if (sc.regClass() != rc) {
                return MachineEnvValidation {
                    kind: MachineEnvValidationKind.WrongRegClassInBucket,
                    offending_reg: sc,
                    reg_class: rc,
                };
            }
            if (pref.contains(sc)) {
                return MachineEnvValidation {
                    kind: MachineEnvValidationKind.ScratchInPreferred,
                    offending_reg: sc,
                    reg_class: rc,
                };
            }
            if (non_pref.contains(sc)) {
                return MachineEnvValidation {
                    kind: MachineEnvValidationKind.ScratchInNonPreferred,
                    offending_reg: sc,
                    reg_class: rc,
                };
            }
        }
    }

    const all_allocatable = PRegSet.fromMachineEnv(env);
    for (slot of env.fixed_stack_slots.items) {
        if (all_allocatable.contains(slot)) {
            return MachineEnvValidation {
                kind: MachineEnvValidationKind.FixedStackSlotInAllocatable,
                offending_reg: slot,
                reg_class: slot.regClass(),
            };
        }
        if (sc := env.scratch_by_class[slot.regClass().index()]) {
            if (sc.eql(slot)) {
                return MachineEnvValidation {
                    kind: MachineEnvValidationKind.FixedStackSlotIsScratch,
                    offending_reg: slot,
                    reg_class: slot.regClass(),
                };
            }
        }
    }

    return MachineEnvValidation { kind: MachineEnvValidationKind.Ok };
}

/// Summary metrics computed over an `Output`.
pub struct OutputMetrics {
    pub num_spillslots: usize = 0,
    pub total_edits: usize = 0,
    pub reg_to_reg_moves: usize = 0,
    pub spills: usize = 0,
    pub reloads: usize = 0,
    pub stack_to_stack_moves: usize = 0,
    pub total_operand_allocs: usize = 0,
    pub reg_operand_allocs: usize = 0,
    pub stack_operand_allocs: usize = 0,
    pub edits_sorted: bool = true,
}

/// Compute detailed movement and allocation metrics for an `Output`.
pub fn analyzeOutput(out: *const Output, env: *const MachineEnv): OutputMetrics {
    let m = OutputMetrics {
        num_spillslots: out.num_spillslots,
        total_edits: out.edits.items.len,
        total_operand_allocs: out.allocs.items.len,
        edits_sorted: true,
    };

    let fixed_stack = PRegSet.fromSlice(env.fixed_stack_slots.items);

    let prev_pos: ProgPoint? = null;
    for (pe of out.edits.items) {
        if (pp := prev_pos) {
            if (pe.pos.lt(pp)) {
                m.edits_sorted = false;
            }
        }
        prev_pos = pe.pos;

        const src_is_stack = pe.edit.src.isStack() or
            (if (r := pe.edit.src.asReg()) fixed_stack.contains(r) else false);
        const dst_is_stack = pe.edit.dst.isStack() or
            (if (r := pe.edit.dst.asReg()) fixed_stack.contains(r) else false);

        if (src_is_stack and dst_is_stack) {
            m.stack_to_stack_moves += 1;
        } else if (src_is_stack) {
            m.reloads += 1;
        } else if (dst_is_stack) {
            m.spills += 1;
        } else {
            m.reg_to_reg_moves += 1;
        }
    }

    for (a of out.allocs.items) {
        if (a.isStack()) {
            m.stack_operand_allocs += 1;
        } else if (a.isReg()) {
            const preg = a.asReg().?;
            if (fixed_stack.contains(preg)) {
                m.stack_operand_allocs += 1;
            } else {
                m.reg_operand_allocs += 1;
            }
        }
    }

    return m;
}

/// Compute reverse postorder (RPO) of reachable blocks in `func`.
pub fn computeReversePostorder(
    alloc: std.mem.Allocator,
    func: Function,
): !std.ArrayListUnmanaged(Block) {
    let cfg = CFGInfo.empty();
    defer cfg.deinit(alloc);
    let ctx = CFGInfoCtx.init();
    defer ctx.deinit(alloc);
    const err = try cfg.initFrom(alloc, func, &ctx);
    if (!err.isOk()) {
        return std.ArrayListUnmanaged(Block).empty;
    }
    let rpo = std.ArrayListUnmanaged(Block).empty;
    try rpo.ensureTotalCapacity(alloc, cfg.postorder.items.len);
    let i: usize = cfg.postorder.items.len;
    while (i > 0) {
        i -= 1;
        rpo.appendAssumeCapacity(cfg.postorder.items[i]);
    }
    return rpo;
}

/// Find all natural loop headers (blocks dominated by a target of a backedge `src -> dst` where `dst` dominates `src`).
pub fn findLoopHeaders(
    alloc: std.mem.Allocator,
    func: Function,
): !std.ArrayListUnmanaged(Block) {
    let cfg = CFGInfo.empty();
    defer cfg.deinit(alloc);
    let ctx = CFGInfoCtx.init();
    defer ctx.deinit(alloc);
    const err = try cfg.initFrom(alloc, func, &ctx);
    if (!err.isOk()) {
        return std.ArrayListUnmanaged(Block).empty;
    }

    let dt = DomTree.init();
    defer dt.deinit(alloc);
    try dt.compute(alloc, func, cfg.postorder.items);

    let seen = std.AutoHashMapUnmanaged(u32, void).empty;
    defer seen.deinit(alloc);
    let headers = std.ArrayListUnmanaged(Block).empty;
    errdefer headers.deinit(alloc);

    for (blk of cfg.postorder.items) {
        for (succ of func.blockSuccs(blk)) {
            if (dt.dominatesBlock(succ, blk)) {
                let gop = try seen.getOrPut(alloc, succ.raw);
                if (!gop.found_existing) {
                    try headers.append(alloc, succ);
                }
            }
        }
    }

    return headers;
}
