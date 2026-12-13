// packages/generator/src/rt.cp — Generator runtime context management and thread-local context stack
// Ported 1:1 from crates.io/generator@0.8.13 (src/rt.rs)

import { Vec } from "cap:collections";
import { RegContext } from "./reg_context.cp";

/// Run-state constants stored in the low bits of `Context.ref_state`.
/// `resume` increments by 1 before entering and `yield` decrements by 1.
pub const REF_IDLE: usize = 0;
pub const REF_ACTIVE: usize = 1;
pub const REF_CANCELLED: usize = 2;
pub const REF_STATE_MASK: usize = 0x3;

/// Yield and coroutine panic error types (mirrors `generator::GenError`).
pub enum GenError {
    /// Normal early termination via `done!()`.
    Done,
    /// Generator was cancelled while suspended.
    Cancel,
    /// Parameter or return value type mismatch across yield boundary.
    TypeErr,
    /// Stack overflow detected by guard page handler.
    StackErr,
    /// Operation invoked outside a valid generator/coroutine context.
    ContextErr,
}

/// Converts an `GenError` variant to its human-readable diagnostic label.
pub fn errorName(err: GenError): string {
    match (err) {
        GenError.Done => return "Done",
        GenError.Cancel => return "Cancel",
        GenError.TypeErr => return "TypeErr",
        GenError.StackErr => return "StackErr",
        GenError.ContextErr => return "ContextErr",
    }
}

/// Represents a captured panic or error payload propagated across generator boundaries.
pub struct PanicPayload {
    pub has_error: bool;
    pub kind: GenError;
    pub message: string;

    pub static fn none(): PanicPayload {
        return PanicPayload {
            has_error: false,
            kind: GenError.Done,
            message: "",
        };
    }

    pub static fn fromError(kind: GenError, msg: string): PanicPayload {
        return PanicPayload {
            has_error: true,
            kind: kind,
            message: msg,
        };
    }

    pub fn isNone(): bool {
        return !_.has_error;
    }

    pub fn isCancel(): bool {
        return _.has_error && _.kind == GenError.Cancel;
    }

    pub fn isDone(): bool {
        return _.has_error && _.kind == GenError.Done;
    }

    pub fn clear(*_) {
        _.has_error = false;
        _.kind = GenError.Done;
        _.message = "";
    }
}

/// Runtime generator context descriptor (mirrors `generator::rt::Context`).
pub struct Context {
    /// Unique context identifier within the current thread's `ContextStack`.
    pub id: usize;
    /// Saved register context for this generator frame.
    pub regs: RegContext;
    /// Parent context ID (`id == 0` for root; root's parent is itself).
    pub parent_id: usize;
    /// Active child context ID (`0` when no child is pushed).
    pub child_id: usize;
    /// True if this context belongs to a generator (not the thread root).
    pub is_gen: bool;
    /// Run-state counter (`REF_IDLE` / `REF_ACTIVE` / `REF_CANCELLED`).
    pub ref_state: usize;
    /// Opaque coroutine local data handle (0 = none; non-zero identifies a coroutine context).
    pub local_data: usize;
    /// Propagated panic / error payload.
    pub err: PanicPayload;
    /// Cached stack guard `[low, high)` bounds for fast-path overflow checking.
    pub stack_guard_low: usize;
    pub stack_guard_high: usize;
    /// True once the overflow handler has delivered `GenError.StackErr` for this context.
    pub overflowed: bool;
    /// Integer slot for untyped coroutine parameter passing (`co_set_para` / `co_get_yield`).
    pub co_para_present: bool;
    pub co_para_value: i64;
    /// Integer slot for untyped coroutine yield value (`co_yield_with`).
    pub co_ret_present: bool;
    pub co_ret_value: i64;

    /// Returns a default unattached generator context (mirrors `Context::new()`).
    pub static fn new(id: usize): Context {
        return Context {
            id: id,
            regs: RegContext.empty(),
            parent_id: 0,
            child_id: 0,
            is_gen: true,
            ref_state: REF_ACTIVE,
            local_data: 0,
            err: PanicPayload.none(),
            stack_guard_low: 0,
            stack_guard_high: 0,
            overflowed: false,
            co_para_present: false,
            co_para_value: 0,
            co_ret_present: false,
            co_ret_value: 0,
        };
    }

    /// Creates the thread root context (not a generator; parent points to self).
    pub static fn root(): Context {
        return Context {
            id: 0,
            regs: RegContext.empty(),
            parent_id: 0,
            child_id: 0,
            is_gen: false,
            ref_state: REF_ACTIVE,
            local_data: 0,
            err: PanicPayload.none(),
            stack_guard_low: 0,
            stack_guard_high: 0,
            overflowed: false,
            co_para_present: false,
            co_para_value: 0,
            co_ret_present: false,
            co_ret_value: 0,
        };
    }

    /// Returns true if this context is a generator (not the thread root).
    pub fn isGenerator(): bool {
        return _.is_gen;
    }

    /// Returns the low-bit run state (`REF_IDLE`, `REF_ACTIVE`, `REF_CANCELLED`).
    pub fn runState(): usize {
        return _.ref_state & REF_STATE_MASK;
    }

    /// Returns true if the generator is currently suspended (`REF_IDLE`).
    pub fn isIdle(): bool {
        return _.runState() == REF_IDLE;
    }

    /// Returns true if the generator is currently executing (`REF_ACTIVE`).
    pub fn isActive(): bool {
        return _.runState() == REF_ACTIVE;
    }

    /// Returns true if the generator has been marked cancelled (`REF_CANCELLED`).
    pub fn isCancelled(): bool {
        return _.runState() == REF_CANCELLED;
    }

    /// Marks the context as suspended upon yield.
    pub fn markYielded(*_) {
        if (_.ref_state > 0) {
            _.ref_state -= 1;
        }
    }

    /// Marks the context as active upon resume.
    pub fn markResumed(*_) {
        _.ref_state += 1;
    }

    /// Marks the context as cancelled.
    pub fn markCancelled(*_) {
        _.ref_state = REF_CANCELLED;
    }

    /// Sets the stack guard bounds cached on this context.
    pub fn setStackGuard(*_, low: usize, high: usize) {
        _.stack_guard_low = low;
        _.stack_guard_high = high;
    }

    /// Checks whether an address falls inside this context's cached guard range.
    pub fn isInStackGuard(addr: usize): bool {
        if (_.stack_guard_high <= _.stack_guard_low) {
            return false;
        }
        return addr >= _.stack_guard_low && addr < _.stack_guard_high;
    }

    /// Sets coroutine local data pointer handle.
    pub fn setLocalData(*_, data: usize) {
        _.local_data = data;
    }

    /// Gets coroutine local data pointer handle.
    pub fn getLocalData(): usize {
        return _.local_data;
    }

    /// Sets coroutine parameter value (`co_set_para`).
    pub fn setCoPara(*_, value: i64) {
        _.co_para_present = true;
        _.co_para_value = value;
    }

    /// Takes coroutine parameter value (`co_get_yield`).
    pub fn takeCoPara(*_): i64? {
        if (!_.co_para_present) {
            return null;
        }
        _.co_para_present = false;
        return _.co_para_value;
    }

    /// Sets coroutine return value (`co_yield_with`).
    pub fn setCoRet(*_, value: i64) {
        _.co_ret_present = true;
        _.co_ret_value = value;
    }

    /// Takes coroutine return value.
    pub fn takeCoRet(*_): i64? {
        if (!_.co_ret_present) {
            return null;
        }
        _.co_ret_present = false;
        return _.co_ret_value;
    }

    /// Records a panic / error payload on this context.
    pub fn setError(*_, kind: GenError, msg: string) {
        _.err = PanicPayload.fromError(kind, msg);
    }

    /// Takes and clears the recorded error payload if present.
    pub fn takeError(*_): PanicPayload {
        const p = _.err;
        _.err.clear();
        return p;
    }
}

/// Thread-local active context stack managing nested generators and coroutines.
/// Mirrors upstream `generator::rt::ContextStack`.
pub struct ContextStack {
    pub frames: Vec<Context>;
    pub next_id: usize;

    /// Initializes a new context stack with the thread root context at index 0.
    pub static fn new(): ContextStack {
        let frames = Vec<Context>.new();
        frames.push(Context.root());
        return ContextStack {
            frames: frames,
            next_id: 1,
        };
    }

    pub fn deinit(*_) {
        _.frames.deinit();
    }

    /// Returns the number of active generator frames (excluding the root frame).
    pub fn depth(): usize {
        if (_.frames.len <= 1) {
            return 0;
        }
        return _.frames.len - 1;
    }

    /// Returns true if the current top frame is a generator (depth > 0).
    pub fn isGenerator(): bool {
        return _.depth() > 0;
    }

    /// Allocates a fresh unique context ID.
    pub fn allocContextId(*_): usize {
        const id = _.next_id;
        _.next_id += 1;
        return id;
    }

    /// Pushes a generator context onto the top of the stack (mirrors `push_context`).
    pub fn pushContext(*_, ctx: Context): usize {
        const parent_idx = _.frames.len - 1;
        let parent_id: usize = 0;
        if (p := _.frames.get(parent_idx)) {
            parent_id = p.id;
        }
        const new_id = if (ctx.id == 0) { _.allocContextId() } else { ctx.id };
        _.frames.push(ctx);
        const top_idx = _.frames.len - 1;
        if (slot := _.frames.getMut(top_idx)) {
            slot.id = new_id;
            slot.parent_id = parent_id;
            slot.is_gen = true;
        }
        return new_id;
    }

    /// Pops the top generator context from the stack (mirrors `pop_context`).
    /// Never pops the root context (index 0).
    pub fn popContext(*_): Context? {
        if (_.frames.len <= 1) {
            return null;
        }
        return _.frames.pop();
    }

    /// Returns a copy of the top context on the stack.
    pub fn top(): Context {
        const idx = _.frames.len - 1;
        if (c := _.frames.get(idx)) {
            return c;
        }
        return Context.root();
    }

    /// Updates the top context in-place.
    pub fn updateTop(*_, ctx: Context) {
        if (_.frames.len == 0) {
            return;
        }
        const idx = _.frames.len - 1;
        _.frames.set(idx, ctx);
    }

    /// Walks down from top to find the nearest coroutine context (`local_data != 0`).
    /// Mirrors upstream `ContextStack::co_ctx()`.
    pub fn coCtxIndex(): usize? {
        if (_.frames.len <= 1) {
            return null;
        }
        let idx = _.frames.len - 1;
        while (idx >= 1) {
            if (c := _.frames.get(idx)) {
                if (c.local_data != 0) {
                    return idx;
                }
            }
            idx -= 1;
        }
        return null;
    }

    /// Returns the coroutine local data of the nearest coroutine context, or 0 if none.
    pub fn getLocalData(): usize {
        const idx = _.coCtxIndex() ?? return 0;
        if (c := _.frames.get(idx)) {
            return c.local_data;
        }
        return 0;
    }

    /// Sets coroutine parameter on the nearest coroutine context (`co_set_para`).
    pub fn coSetPara(*_, value: i64): bool {
        const idx = _.coCtxIndex() ?? return false;
        if (c := _.frames.getMut(idx)) {
            c.setCoPara(value);
            return true;
        }
        return false;
    }

    /// Takes coroutine parameter from the nearest coroutine context (`co_get_yield`).
    pub fn coGetYield(*_): i64? {
        const idx = _.coCtxIndex() ?? return null;
        if (c := _.frames.getMut(idx)) {
            return c.takeCoPara();
        }
        return null;
    }

    /// Records a yielded value on the nearest coroutine context (`co_yield_with`).
    pub fn coYieldWith(*_, value: i64): GenError? {
        const idx = _.coCtxIndex() ?? return GenError.ContextErr;
        if (c := _.frames.getMut(idx)) {
            if (c.ref_state != REF_ACTIVE) {
                return GenError.Cancel;
            }
            c.setCoRet(value);
            c.markYielded();
            return null;
        }
        return GenError.ContextErr;
    }

    /// Resets the context stack back to only the root context.
    pub fn clear(*_) {
        while (_.frames.len > 1) {
            * = _.frames.pop();
        }
    }
}

/// Thread-local singleton runtime context stack (initialized lazily).
let g_rt_initialized: bool = false;
let g_rt_depth: usize = 0;
let g_rt_local_data: usize = 0;
let g_rt_active_id: usize = 0;

/// Checks whether code is currently executing inside a generator context.
/// Mirrors upstream `generator::is_generator()`.
pub fn isGenerator(): bool {
    return g_rt_depth > 0;
}

/// Returns the local data handle associated with the active coroutine context (0 if none).
/// Mirrors upstream `generator::get_local_data()`.
pub fn getLocalData(): usize {
    return g_rt_local_data;
}

/// Enters a generator execution frame in thread-local runtime tracking.
pub fn enterGeneratorFrame(ctx_id: usize, local_data: usize) {
    g_rt_initialized = true;
    g_rt_depth += 1;
    g_rt_active_id = ctx_id;
    if (local_data != 0) {
        g_rt_local_data = local_data;
    }
}

/// Leaves a generator execution frame in thread-local runtime tracking.
pub fn leaveGeneratorFrame(prev_id: usize, prev_local_data: usize) {
    if (g_rt_depth > 0) {
        g_rt_depth -= 1;
    }
    g_rt_active_id = prev_id;
    g_rt_local_data = prev_local_data;
}

/// Returns the current nesting depth of active generator frames.
pub fn activeGeneratorDepth(): usize {
    return g_rt_depth;
}

/// Returns the active context ID (0 = root).
pub fn activeContextId(): usize {
    return g_rt_active_id;
}
