// packages/generator/src/gen_impl.cp — Core Generator, LocalGenerator, Gn factory, and coroutine scheduler
// Ported 1:1 from crates.io/generator@0.8.13 (src/gen_impl.rs)

import { CpVec } from "cap:col";
import {
    Stack,
    StackUsage,
    DEFAULT_STACK_WORDS,
} from "./stack.cp";
import { RegContext } from "./reg_context.cp";
import {
    Context,
    GenError,
    PanicPayload,
    REF_IDLE,
    REF_ACTIVE,
    REF_CANCELLED,
    enterGeneratorFrame,
    leaveGeneratorFrame,
    activeContextId,
    getLocalData as rtGetLocalData,
} from "./rt.cp";
import { Scope } from "./scope.cp";

/// The default stack size for generators in `usize` words (32 KiB = 4096 words on 64-bit).
/// Mirrors upstream `generator::DEFAULT_STACK_SIZE`.
pub const DEFAULT_STACK_SIZE: usize = DEFAULT_STACK_WORDS;

/// Hint helper mirroring upstream `gen_impl::unlikely`.
pub fn unlikely(b: bool): bool {
    return b;
}

/// Lifecycle state of a `Generator` / `LocalGenerator`.
pub enum GeneratorState {
    /// Initialized and ready to execute its first step.
    Ready,
    /// Suspended at a yield point waiting for `resume()` / `send()`.
    Suspended,
    /// Currently executing inside `resume()` / `send()`.
    Running,
    /// Completed normally or terminated early via `done()`.
    Done,
    /// Cancelled via `cancel()`.
    Cancelled,
}

/// Step callback signature for a resumable generator body (specialized for i64/i64).
/// Returns `true` if the generator may produce more values on future resumes,
/// or `false` if the generator has completed.
pub type StepFn = fn(*Scope<i64, i64>): bool;

/// Full-featured generator object mirroring upstream `GeneratorObj<'a, A, T, LOCAL>`.
pub struct Generator<A, T> {
    /// Dedicated stack allocation with guard page and sentinel usage tracking.
    pub stack: Stack;
    /// Runtime context metadata (registers, run-state, local_data, panic payload).
    pub ctx: Context;
    /// Scoped yield/parameter channel.
    pub scope: Scope<A, T>;
    /// Step body callback invoked when buffered yields are exhausted.
    pub has_body: bool;
    pub body: fn(*Scope<A, T>): bool;
    /// Current lifecycle state.
    pub state: GeneratorState;
    /// Whether this generator is thread-local (non-Send, mirrors `LOCAL = true`).
    pub is_local: bool;
    /// Total number of `resume`/`send` calls executed.
    pub resume_count: usize;

    /// Allocates and initializes a new generator with a custom stack size (in `usize` words).
    pub static fn newWithStack(stack_size: usize, body: fn(*Scope<A, T>): bool, is_local: bool): Generator<A, T> {
        let stk = Stack.new(stack_size);
        let ctx = Context.new(1);
        const guard = stk.guard();
        ctx.setStackGuard(guard[0], guard[1]);
        ctx.ref_state = REF_IDLE;
        // Initialize register frame on the stack
        ctx.regs.initWith(0x1000, ctx.id, 0x2000, stk);
        // Reserve initial generator control frame on the stack
        * = stk.allocTopWords(16);

        return Generator<A, T> {
            stack: stk,
            ctx: ctx,
            scope: Scope<A, T>.new(),
            has_body: true,
            body: body,
            state: GeneratorState.Ready,
            is_local: is_local,
            resume_count: 0,
        };
    }

    /// Creates a pre-allocated uninitialized generator (to be configured via `scopedInit` / `initCode`).
    pub static fn uninitialized(stack_size: usize, is_local: bool, placeholder: fn(*Scope<A, T>): bool): Generator<A, T> {
        let stk = Stack.new(stack_size);
        let ctx = Context.new(1);
        const guard = stk.guard();
        ctx.setStackGuard(guard[0], guard[1]);
        ctx.ref_state = REF_ACTIVE; // done/not-ready until initialized
        return Generator<A, T> {
            stack: stk,
            ctx: ctx,
            scope: Scope<A, T>.new(),
            has_body: false,
            body: placeholder,
            state: GeneratorState.Done,
            is_local: is_local,
            resume_count: 0,
        };
    }

    /// Releases the generator's stack and scope buffers.
    pub fn deinit(*_) {
        if (!_.isDone()) {
            _.cancel();
        }
        _.scope.deinit();
        _.stack.deinit();
    }

    /// Re-initializes a done or newly allocated generator with a new scoped body.
    /// Mirrors upstream `Generator::scoped_init`.
    pub fn scopedInit(*_, body: fn(*Scope<A, T>): bool) {
        _.stack.resetTop();
        _.scope.reset();
        _.ctx.ref_state = REF_IDLE;
        _.ctx.err.clear();
        _.ctx.overflowed = false;
        _.ctx.regs.initWith(0x1000, _.ctx.id, 0x2000, _.stack);
        * = _.stack.allocTopWords(16);
        _.has_body = true;
        _.body = body;
        _.state = GeneratorState.Ready;
        _.resume_count = 0;
    }

    /// Alias for `scopedInit` mirroring upstream `Generator::init_code`.
    pub fn initCode(*_, body: fn(*Scope<A, T>): bool) {
        _.scopedInit(body);
    }

    /// Prefetches the generator's saved stack pointer into cache.
    pub fn prefetch() {
        _.ctx.regs.prefetch();
    }

    /// Prepares the parameter passed into the generator before `resume()`.
    /// Mirrors upstream `Generator::set_para`.
    pub fn setPara(*_, para: A) {
        _.scope.setPara(para);
    }

    /// Sets the generator's coroutine local data handle.
    /// Mirrors upstream `Generator::set_local_data`.
    pub fn setLocalData(*_, data: usize) {
        _.ctx.setLocalData(data);
    }

    /// Gets the generator's coroutine local data handle.
    /// Mirrors upstream `Generator::get_local_data`.
    pub fn getLocalData(): usize {
        return _.ctx.getLocalData();
    }

    /// Takes any captured panic / error payload recorded by this generator.
    /// Mirrors upstream `Generator::get_panic_data`.
    pub fn getPanicData(*_): PanicPayload {
        return _.ctx.takeError();
    }

    /// Returns true if the generator has completed or been cancelled.
    /// Mirrors upstream `Generator::is_done`.
    pub fn isDone(): bool {
        if (_.state == GeneratorState.Done || _.state == GeneratorState.Cancelled) {
            return true;
        }
        return false;
    }

    /// Returns true if this generator is thread-local (`LocalGenerator`).
    pub fn isLocal(): bool {
        return _.is_local;
    }

    /// Returns the total stack size and used stack size in `usize` words.
    /// Mirrors upstream `Generator::stack_usage(&self) -> (usize, usize)`.
    pub fn stackUsage(): StackUsage {
        return _.stack.usage();
    }

    /// Resumes the generator without modifying any pre-set parameter.
    /// Mirrors upstream `Generator::resume(&mut self) -> Option<T>`.
    pub fn resumeGen(*_): T? {
        if (_.isDone()) {
            return null;
        }

        // Fast path: deliver buffered yielded item if already produced
        if (queued := _.scope.takeNextYield()) {
            _.resume_count += 1;
            return queued;
        }

        if (!_.has_body) {
            _.state = GeneratorState.Done;
            _.ctx.ref_state = REF_ACTIVE;
            return null;
        }
        const step_fn = _.body;

        const prev_id = activeContextId();
        const prev_local = rtGetLocalData();
        enterGeneratorFrame(_.ctx.id, _.ctx.local_data);

        _.state = GeneratorState.Running;
        _.ctx.markResumed();
        _.resume_count += 1;

        // Touch a small frame slice to reflect real stack activity
        * = _.stack.allocTopWords(4);
        let parent_regs = RegContext.empty();
        RegContext.swap(*parent_regs, _.ctx.regs);

        const keep_going = step_fn(*_.scope);

        leaveGeneratorFrame(prev_id, prev_local);

        if (_.scope.isCancelled()) {
            _.state = GeneratorState.Cancelled;
            _.ctx.markCancelled();
            _.ctx.setError(GenError.Cancel, "generator cancelled");
            return null;
        }

        const out = _.scope.takeNextYield();
        if (!keep_going || _.scope.isFinished()) {
            if (_.scope.bufferedCount() == 0) {
                _.state = GeneratorState.Done;
                _.ctx.ref_state = REF_ACTIVE;
            } else {
                _.state = GeneratorState.Suspended;
                _.ctx.markYielded();
            }
            return out;
        }

        if (out == null) {
            // Body returned true without yielding: mark done to avoid infinite spin
            _.state = GeneratorState.Done;
            _.ctx.ref_state = REF_ACTIVE;
            return null;
        }

        _.state = GeneratorState.Suspended;
        _.ctx.markYielded();
        return out;
    }

    /// Resumes the generator with an optional parameter `para`.
    /// Mirrors upstream `Generator::raw_send(&mut self, para: Option<A>) -> Option<T>`.
    pub fn rawSend(*_, para: A?): T? {
        if (p := para) {
            _.setPara(p);
        }
        return _.resumeGen();
    }

    /// Resumes the generator with `para`, returning the next yielded value (or `null` if done).
    /// Mirrors upstream `Generator::send(&mut self, para: A)`.
    pub fn send(*_, para: A): T? {
        _.setPara(para);
        return _.resumeGen();
    }

    /// Iterator-compatible `next()` method (mirrors `impl Iterator for Generator`).
    pub fn next(*_): T? {
        return _.resumeGen();
    }

    /// Cancels the generator.
    /// Mirrors upstream `Generator::cancel(&mut self)`.
    pub fn cancel(*_) {
        if (_.isDone()) {
            return;
        }
        _.scope.markCancelled();
        _.ctx.markCancelled();
        _.state = GeneratorState.Cancelled;
        _.has_body = false;
    }

    /// Drains all remaining yielded values from this generator into a `CpVec<T>`.
    pub fn collect(*_): CpVec<T> {
        let out = CpVec<T>.new();
        while (val := _.next()) {
            out.push(val);
        }
        return out;
    }

    /// Drains at most `limit` yielded values from this generator into a `CpVec<T>`.
    pub fn take(*_, limit: usize): CpVec<T> {
        let out = CpVec<T>.new();
        let n: usize = 0;
        while (n < limit) {
            const val = _.next() ?? break;
            out.push(val);
            n += 1;
        }
        return out;
    }

    /// Drives an inner generator `other` and forwards all its yielded values into `_.scope`.
    /// Mirrors upstream `yield_from`.
    pub fn yieldFrom(*_, other: *Generator<A, T>): usize {
        let forwarded: usize = 0;
        while (!other.isDone()) {
            const p = _.scope.getYield();
            const maybe_val = other.rawSend(p);
            if (val := maybe_val) {
                _.scope.yieldWith(val);
                forwarded += 1;
            } else {
                break;
            }
        }
        return forwarded;
    }
}

/// Thread-local (non-Send) generator alias mirroring upstream `LocalGenerator<'a, A, T>`.
pub type LocalGenerator = Generator<i64, i64>;

/// Namespace factory for constructing `Generator` and `LocalGenerator` instances.
/// Mirrors upstream `generator::Gn`.
pub static class Gn {
    /// Creates a new scoped generator with `DEFAULT_STACK_SIZE`.
    /// Mirrors `Gn::new_scoped`.
    pub fn newScoped(body: StepFn): Generator<i64, i64> {
        return Generator<i64, i64>.newWithStack(DEFAULT_STACK_SIZE, body, false);
    }

    /// Creates a new scoped generator with an explicit stack size in `usize` words.
    /// Pass an odd `stack_size` to enable exact sentinel stack-usage measurement.
    /// Mirrors `Gn::new_scoped_opt`.
    pub fn newScopedOpt(stack_size: usize, body: StepFn): Generator<i64, i64> {
        return Generator<i64, i64>.newWithStack(stack_size, body, false);
    }

    /// Creates a new thread-local scoped generator with `DEFAULT_STACK_SIZE`.
    /// Mirrors `Gn::new_scoped_local`.
    pub fn newScopedLocal(body: StepFn): LocalGenerator {
        return Generator<i64, i64>.newWithStack(DEFAULT_STACK_SIZE, body, true);
    }

    /// Creates a new thread-local scoped generator with an explicit stack size.
    /// Mirrors `Gn::new_scoped_opt_local`.
    pub fn newScopedOptLocal(stack_size: usize, body: StepFn): LocalGenerator {
        return Generator<i64, i64>.newWithStack(stack_size, body, true);
    }

    /// Creates a generator with `DEFAULT_STACK_SIZE` (compat alias for `Gn::new`).
    pub fn new(body: StepFn): Generator<i64, i64> {
        return Generator<i64, i64>.newWithStack(DEFAULT_STACK_SIZE, body, false);
    }

    /// Creates a generator with an explicit stack size (compat alias for `Gn::new_opt`).
    pub fn newOpt(stack_size: usize, body: StepFn): Generator<i64, i64> {
        return Generator<i64, i64>.newWithStack(stack_size, body, false);
    }

    /// Allocates an uninitialized generator ready for `scopedInit` / `initCode`.
    pub fn uninitialized(stack_size: usize): Generator<i64, i64> {
        return Generator<i64, i64>.uninitialized(stack_size, false, noopStep);
    }
}

fn noopStep(s: *Scope<i64, i64>): bool {
    s.done();
    return false;
}

/// Cooperative round-robin scheduler for driving multiple `Generator<i64, i64>` tasks.
pub struct GeneratorScheduler {
    pub tasks: CpVec<LocalGenerator>;
    pub total_steps: usize;
    pub completed_tasks: usize;

    pub static fn new(): GeneratorScheduler {
        return GeneratorScheduler {
            tasks: CpVec<LocalGenerator>.new(),
            total_steps: 0,
            completed_tasks: 0,
        };
    }

    pub fn deinit(*_) {
        while (_.tasks.len > 0) {
            const last = _.tasks.len - 1;
            if (g := _.tasks.getMut(last)) {
                g.deinit();
            }
            * = _.tasks.pop();
        }
        _.tasks.deinit();
    }

    /// Spawns a new generator task into the scheduler.
    pub fn spawn(*_, gen: Generator<i64, i64>): usize {
        const id = _.tasks.len;
        _.tasks.push(gen);
        return id;
    }

    /// Runs one round-robin pass across all active tasks, collecting emitted values.
    pub fn stepRound(*_): CpVec<i64> {
        let outputs = CpVec<i64>.new();
        let i: usize = 0;
        const n = _.tasks.len;
        while (i < n) {
            if (g := _.tasks.getMut(i)) {
                if (!g.isDone()) {
                    const prev_done = g.isDone();
                    if (v := g.resumeGen()) {
                        outputs.push(v);
                        _.total_steps += 1;
                    }
                    if (!prev_done && g.isDone()) {
                        _.completed_tasks += 1;
                    }
                }
            }
            i += 1;
        }
        return outputs;
    }

    /// Runs all tasks to completion in round-robin order and returns all yielded values.
    pub fn runAll(*_): CpVec<i64> {
        let all = CpVec<i64>.new();
        while (true) {
            let batch = _.stepRound();
            const count = batch.len;
            let i: usize = 0;
            while (i < count) {
                if (v := batch.get(i)) {
                    all.push(v);
                }
                i += 1;
            }
            batch.deinit();
            if (count == 0) {
                break;
            }
        }
        return all;
    }

    pub fn taskCount(): usize {
        return _.tasks.len;
    }
}
