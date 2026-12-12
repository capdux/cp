// Top-level register allocation entry points (`run`, `runWithCtx`, `runAndCheck`, `validateFunctionSsa`).
// Ported from `crates.io/regalloc2@0.15.4/src/lib.rs`.

const std = @import("std");
import {
    Algorithm,
    Function,
    MachineEnv,
    Output,
    RegAllocError,
    RegallocOptions,
    RegAllocResult,
} from "./types.cp";
import { CFGInfo, CFGInfoCtx } from "./cfg.cp";
import { validateSsa } from "./ssa.cp";
import { IonCtx } from "./ion_data.cp";
import { runIon, runIonWithCtx } from "./ion_mod.cp";
import { runFastalloc } from "./fastalloc.cp";
import { Checker, CheckerErrors } from "./checker.cp";

/// Run the register allocator selected by `options.algorithm` (`Ion` or `Fastalloc`).
pub fn run(
    alloc: std.mem.Allocator,
    func: Function,
    env: *const MachineEnv,
    options: RegallocOptions,
): !RegAllocResult {
    return switch (options.algorithm) {
        .Ion => try runIon(alloc, func, env, options.verbose_log, options.validate_ssa),
        .Fastalloc => try runFastalloc(alloc, func, env, options.verbose_log, options.validate_ssa),
    };
}

/// Run the register allocator reusing a caller-owned `IonCtx`.
/// On success, the allocation result is stored in `ctx.output`.
pub fn runWithCtx(
    alloc: std.mem.Allocator,
    func: Function,
    env: *const MachineEnv,
    options: RegallocOptions,
    ctx: *IonCtx,
): !RegAllocError {
    switch (options.algorithm) {
        .Ion => {
            return try runIonWithCtx(alloc, func, env, ctx, options.verbose_log, options.validate_ssa);
        },
        .Fastalloc => {
            let res = try runFastalloc(alloc, func, env, options.verbose_log, options.validate_ssa);
            if (!res.isOk()) {
                res.deinit(alloc);
                return res.err;
            }
            ctx.output.deinit(alloc);
            ctx.output = res.output;
            return RegAllocError.ok();
        },
    }
}

/// Validate CFG + SSA invariants on `func` without running allocation.
pub fn validateFunctionSsa(alloc: std.mem.Allocator, func: Function): !RegAllocError {
    let cfg = CFGInfo.empty();
    defer cfg.deinit(alloc);
    let cfg_ctx = CFGInfoCtx.init();
    defer cfg_ctx.deinit(alloc);
    const cfg_err = try cfg.initFrom(alloc, func, &cfg_ctx);
    if (!cfg_err.isOk()) {
        return cfg_err;
    }
    return try validateSsa(alloc, func, &cfg);
}

/// Verify an existing `Output` against `func` and `env` using the symbolic `Checker`.
pub fn checkOutput(
    alloc: std.mem.Allocator,
    func: Function,
    env: *const MachineEnv,
    out: *const Output,
): !CheckerErrors {
    let checker = try Checker.init(alloc, func, env);
    defer checker.deinit();
    try checker.prepare(out);
    return try checker.run();
}
