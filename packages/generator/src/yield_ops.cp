// packages/generator/src/yield_ops.cp — Standalone yield, coroutine yield, and yield_from helpers
// Ported 1:1 from crates.io/generator@0.8.13 (src/yield_.rs)

import {
    ContextStack,
    GenError,
    isGenerator,
    REF_ACTIVE,
} from "./rt.cp";
import { RegContext } from "./reg_context.cp";
import { Scope } from "./scope.cp";

/// Result of a standalone yield operation outside a direct `Scope` callback.
pub struct YieldOutcome<A> {
    pub ok: bool;
    pub err: GenError?;
    pub received: A?;

    pub static fn success(received: A?): YieldOutcome<A> {
        return YieldOutcome<A> {
            ok: true,
            err: null,
            received: received,
        };
    }

    pub static fn failure(err: GenError): YieldOutcome<A> {
        return YieldOutcome<A> {
            ok: false,
            err: err,
            received: null,
        };
    }
}

/// Terminates the active generator scope cleanly without yielding another value.
/// Mirrors upstream `done!()` / `generator::done()`.
pub fn done(scope: *Scope<i64, i64>): GenError {
    scope.done();
    return GenError.Done;
}

/// Yields a value through a `Scope<i64, i64>` without reading the sent parameter.
/// Mirrors upstream `generator::yield_with`.
pub fn yieldWith(scope: *Scope<i64, i64>, v: i64) {
    scope.yieldWith(v);
}

/// Reads and consumes the parameter sent into `scope`.
/// Mirrors upstream `generator::get_yield`.
pub fn getYield(scope: *Scope<i64, i64>): i64? {
    return scope.getYield();
}

/// Yields a value `v` and returns the next sent parameter from `scope`.
/// Mirrors upstream `generator::yield_`.
pub fn yieldValue(scope: *Scope<i64, i64>, v: i64): i64? {
    return scope.yieldValue(v);
}

/// Switches control back to the parent context on a `ContextStack`.
/// Mirrors upstream `generator::yield_::raw_yield_now`.
pub fn rawYieldNow(env: *ContextStack): GenError? {
    if (!env.isGenerator()) {
        return GenError.ContextErr;
    }
    const popped = env.popContext() ?? return GenError.ContextErr;
    let cur_regs = popped.regs;
    const parent = env.top();
    RegContext.swap(*cur_regs, parent.regs);
    return null;
}

/// Yields from the current generator context on `env`.
/// Mirrors upstream `generator::yield_::yield_now`.
pub fn yieldNow(env: *ContextStack): GenError? {
    return rawYieldNow(env);
}

/// Yields a value `v` from the nearest coroutine context (`local_data != 0`) on `env`.
/// Mirrors upstream `generator::co_yield_with`.
pub fn coYieldWith(env: *ContextStack, v: i64): GenError? {
    const err = env.coYieldWith(v);
    if (e := err) {
        return e;
    }
    const cur_idx = env.coCtxIndex() ?? return GenError.ContextErr;
    if (ctx := env.frames.get(cur_idx)) {
        if (ctx.ref_state == REF_ACTIVE) {
            return null;
        }
    }
    return null;
}

/// Gets the parameter sent to the current coroutine context on `env`.
/// Mirrors upstream `generator::co_get_yield`.
pub fn coGetYield(env: *ContextStack): i64? {
    return env.coGetYield();
}

/// Sets a parameter on the current coroutine context on `env`.
/// Mirrors upstream `generator::co_set_para`.
pub fn coSetPara(env: *ContextStack, para: i64): bool {
    return env.coSetPara(para);
}

/// Checks if the thread-local runtime is currently executing inside a generator,
/// returning `GenError.ContextErr` otherwise.
pub fn assertInGenerator(): GenError? {
    if (!isGenerator()) {
        return GenError.ContextErr;
    }
    return null;
}
