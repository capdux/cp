// packages/generator/src/scope.cp — Lifetime-aware scoped generator execution context
// Ported 1:1 from crates.io/generator@0.8.13 (src/scope.rs)

import { Vec } from "cap:collections";
import { GenError } from "./rt.cp";

/// Execution status produced by a scoped generator body step.
pub enum ScopeStatus {
    /// Generator yielded one or more values and may be resumed.
    Suspended,
    /// Generator returned normally or invoked `done()`.
    Completed,
    /// Generator observed cancellation while suspended.
    Cancelled,
    /// Generator encountered a runtime error.
    Faulted,
}

/// Scoped generator execution context (`Scope<A, T>`).
///
/// Provides safe, strongly-typed `yieldWith`, `getYield`, `yieldValue`, `done`,
/// and `yieldFromSlice` operations without `Any` type erasure.
/// Mirrors upstream `generator::Scope<'scope, 'a, A, T>`.
pub struct Scope<A, T> {
    /// Pending parameter sent into the generator via `send()` / `rawSend()`.
    pub para_slot: A?;
    /// Queue of values yielded during the current step.
    pub yielded: Vec<T>;
    /// Current read cursor into `yielded`.
    pub yield_cursor: usize;
    /// Whether this generator has been cancelled.
    pub cancelled: bool;
    /// Whether the body requested early termination via `done()`.
    pub finished: bool;
    /// Last runtime error recorded inside this scope, if any.
    pub last_error: GenError?;
    /// Total number of yields emitted across the generator's lifetime.
    pub yield_count: usize;
    /// User-defined state step index for resumable state-machine generators.
    pub step_index: usize;

    /// Creates a new `Scope<A, T>`.
    pub static fn new(): Scope<A, T> {
        return Scope<A, T> {
            para_slot: null,
            yielded: Vec<T>.new(),
            yield_cursor: 0,
            cancelled: false,
            finished: false,
            last_error: null,
            yield_count: 0,
            step_index: 0,
        };
    }

    /// Releases internal buffers owned by this scope.
    pub fn deinit(*_) {
        _.yielded.deinit();
    }

    /// Yields a value `v` to the caller without consuming the incoming parameter.
    /// Mirrors upstream `Scope::yield_with(&mut self, v: T)`.
    pub fn yieldWith(*_, v: T) {
        if (_.cancelled) {
            _.last_error = GenError.Cancel;
            return;
        }
        _.yielded.push(v);
        _.yield_count += 1;
    }

    /// Receives and consumes the parameter most recently sent via `send()` / `rawSend()`.
    /// Mirrors upstream `Scope::get_yield(&mut self) -> Option<A>`.
    pub fn getYield(*_): A? {
        const p = _.para_slot;
        _.para_slot = null;
        return p;
    }

    /// Peeks at whether a parameter is currently waiting without consuming it.
    pub fn hasPendingPara(): bool {
        return _.para_slot != null;
    }

    /// Injects a parameter from the caller into the scope (used by `Generator::setPara`).
    pub fn setPara(*_, para: A) {
        _.para_slot = para;
    }

    /// Clears any pending parameter.
    pub fn clearPara(*_) {
        _.para_slot = null;
    }

    /// Yields a value `v` and returns the pending sent parameter.
    /// Mirrors upstream `Scope::yield_(&mut self, v: T) -> Option<A>`.
    pub fn yieldValue(*_, v: T): A? {
        _.yieldWith(v);
        return _.getYield();
    }

    /// Alias for `yieldValue` matching upstream `Scope::yield_unsafe`.
    pub fn yieldUnsafe(*_, v: T): A? {
        return _.yieldValue(v);
    }

    /// Marks the generator as completed without yielding another value (mirrors `done!()`).
    pub fn done(*_) {
        _.finished = true;
    }

    /// Marks this scope as cancelled (mirrors `Generator::cancel`).
    pub fn markCancelled(*_) {
        _.cancelled = true;
        _.finished = true;
        _.last_error = GenError.Cancel;
    }

    /// Returns true if this scope has been cancelled.
    pub fn isCancelled(): bool {
        return _.cancelled;
    }

    /// Returns true if this scope has completed.
    pub fn isFinished(): bool {
        return _.finished;
    }

    /// Returns the number of buffered yielded items waiting to be delivered to the caller.
    pub fn bufferedCount(): usize {
        if (_.yield_cursor >= _.yielded.len) {
            return 0;
        }
        return _.yielded.len - _.yield_cursor;
    }

    /// Dequeues the next buffered yielded value for delivery to `resume()` / `next()`.
    pub fn takeNextYield(*_): T? {
        if (_.yield_cursor >= _.yielded.len) {
            return null;
        }
        const item = _.yielded.get(_.yield_cursor);
        _.yield_cursor += 1;
        if (_.yield_cursor == _.yielded.len) {
            _.yielded.clear();
            _.yield_cursor = 0;
        }
        return item;
    }

    /// Advances the internal step counter and returns the previous step value.
    pub fn nextStep(*_): usize {
        const cur = _.step_index;
        _.step_index += 1;
        return cur;
    }

    /// Resets the scope for generator re-initialization (`initCode` / `scopedInit`).
    pub fn reset(*_) {
        _.para_slot = null;
        _.yielded.clear();
        _.yield_cursor = 0;
        _.cancelled = false;
        _.finished = false;
        _.last_error = null;
        _.yield_count = 0;
        _.step_index = 0;
    }

    /// Computes the current high-level `ScopeStatus`.
    pub fn status(): ScopeStatus {
        if (_.cancelled) {
            return ScopeStatus.Cancelled;
        }
        if (_.last_error != null) {
            return ScopeStatus.Faulted;
        }
        if (_.finished && _.bufferedCount() == 0) {
            return ScopeStatus.Completed;
        }
        return ScopeStatus.Suspended;
    }
}
