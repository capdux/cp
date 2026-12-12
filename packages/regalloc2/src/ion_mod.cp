// Ion backtracking register allocator top-level pipeline driver.
// Ported from `crates.io/regalloc2@0.15.4/src/ion/mod.rs`.

const std = @import("std");
import { Function, MachineEnv, ProgPointEdit, RegAllocError, RegAllocResult } from "./types.cp";
import { validateSsa } from "./ssa.cp";
import { IonCtx, IonEnv } from "./ion_data.cp";
import {
    buildLiveranges,
    computeLiveness,
    createPregsAndVregs,
    fixupMultiFixedVregs,
} from "./ion_liveranges.cp";
import { mergeVregBundles, queueBundles } from "./ion_merge.cp";
import { processBundles } from "./ion_process.cp";
import { allocateSpillslots, tryAllocatingRegsForSpilledBundles } from "./ion_spill.cp";
import { applyAllocationsAndInsertMoves, resolveInsertedMoves } from "./ion_moves.cp";

/// Run the Ion backtracking register allocator reusing a caller-owned `IonCtx`.
pub fn runIonWithCtx(
    alloc: std.mem.Allocator,
    func: Function,
    mach_env: *const MachineEnv,
    ctx: *IonCtx,
    enable_annotations: bool,
    enable_ssa_checker: bool,
): !RegAllocError {
    const cfg_err = try ctx.cfginfo.initFrom(alloc, func, &ctx.cfginfo_ctx);
    if (!cfg_err.isOk()) {
        return cfg_err;
    }

    if (enable_ssa_checker) {
        const ssa_err = try validateSsa(alloc, func, &ctx.cfginfo);
        if (!ssa_err.isOk()) {
            return ssa_err;
        }
    }

    ctx.annotations_enabled = enable_annotations;
    let env = IonEnv.init(alloc, func, mach_env, ctx);

    try createPregsAndVregs(&env);

    const live_err = try computeLiveness(&env);
    if (!live_err.isOk()) {
        return live_err;
    }

    const lr_err = try buildLiveranges(&env);
    if (!lr_err.isOk()) {
        return lr_err;
    }

    try fixupMultiFixedVregs(&env);
    try mergeVregBundles(&env);
    try queueBundles(&env);

    const proc_err = try processBundles(&env);
    if (!proc_err.isOk()) {
        return proc_err;
    }

    try tryAllocatingRegsForSpilledBundles(&env);
    try allocateSpillslots(&env);

    let inserted_moves = try applyAllocationsAndInsertMoves(&env);
    defer inserted_moves.deinit(alloc);

    let edits = try resolveInsertedMoves(&env, &inserted_moves);
    defer edits.deinit(alloc);

    try ctx.output.edits.ensureTotalCapacity(alloc, edits.len());
    for (entry of edits.edits.items) {
        ctx.output.edits.appendAssumeCapacity(ProgPointEdit {
            pos: entry.pos_prio.pos,
            edit: entry.edit,
        });
    }

    return RegAllocError.ok();
}

/// Run the Ion backtracking register allocator with a fresh temporary `IonCtx`.
pub fn runIon(
    alloc: std.mem.Allocator,
    func: Function,
    mach_env: *const MachineEnv,
    enable_annotations: bool,
    enable_ssa_checker: bool,
): !RegAllocResult {
    let ctx = IonCtx.init();
    defer ctx.deinit(alloc);

    const err = try runIonWithCtx(alloc, func, mach_env, &ctx, enable_annotations, enable_ssa_checker);
    if (!err.isOk()) {
        return RegAllocResult.fail(err);
    }

    const out = ctx.output;
    ctx.output = @TypeOf(ctx.output).empty();
    return RegAllocResult.ok(out);
}
