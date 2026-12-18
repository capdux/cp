// packages/generator/src/combinators.cp — Higher-level generator pipelines, adapters, and stack diagnostics
// Extends crates.io/generator@0.8.13 core primitives with ergonomic pure-CP iterator/coroutine combinators

import { CpVec } from "cap:col";
import { Generator, Gn, DEFAULT_STACK_SIZE } from "./gen_impl.cp";
import { Scope } from "./scope.cp";
import { Stack, StackUsage, WORD_SIZE } from "./stack.cp";
import { TargetArch, archAbiInfo, Registers } from "./arch_detail.cp";
import { ALL_TARGET_ARCHS, archProfile, validateCallFrame, buildCallFrameForArch } from "./arch_targets.cp";

/// Range generator configuration producing `[start, end)` with step `step`.
pub struct RangeGenerator {
    pub current: i64;
    pub end: i64;
    pub step: i64;
    pub exhausted: bool;

    pub static fn new(start: i64, end: i64, step: i64): RangeGenerator {
        const valid_step = if (step == 0) { 1 } else { step };
        const done = (valid_step > 0 && start >= end) || (valid_step < 0 && start <= end);
        return RangeGenerator {
            current: start,
            end: end,
            step: valid_step,
            exhausted: done,
        };
    }

    pub fn next(*_): i64? {
        if (_.exhausted) {
            return null;
        }
        const val = _.current;
        _.current += _.step;
        if ((_.step > 0 && _.current >= _.end) || (_.step < 0 && _.current <= _.end)) {
            _.exhausted = true;
        }
        return val;
    }

    pub fn isDone(): bool {
        return _.exhausted;
    }

    pub fn remaining(): usize {
        if (_.exhausted) {
            return 0;
        }
        if (_.step > 0) {
            const diff = _.end - _.current;
            if (diff <= 0) {
                return 0;
            }
            return ((diff + _.step - 1) / _.step) as usize;
        }
        const neg_step = -_.step;
        const diff = _.current - _.end;
        if (diff <= 0) {
            return 0;
        }
        return ((diff + neg_step - 1) / neg_step) as usize;
    }

    pub fn collect(*_): CpVec<i64> {
        let out = CpVec<i64>.new();
        while (v := _.next()) {
            out.push(v);
        }
        return out;
    }
}

/// Maps each yielded `i64` from an underlying `Generator<A, i64>` through a transform function.
pub struct MapGenerator<A> {
    pub inner: Generator<A, i64>;
    pub mapper: fn(i64): i64;

    pub static fn new(inner: Generator<A, i64>, mapper: fn(i64): i64): MapGenerator<A> {
        return MapGenerator<A> {
            inner: inner,
            mapper: mapper,
        };
    }

    pub fn deinit(*_) {
        _.inner.deinit();
    }

    pub fn next(*_): i64? {
        const raw = _.inner.next() ?? return null;
        const f = _.mapper;
        return f(raw);
    }

    pub fn isDone(): bool {
        return _.inner.isDone();
    }

    pub fn collect(*_): CpVec<i64> {
        let out = CpVec<i64>.new();
        while (v := _.next()) {
            out.push(v);
        }
        return out;
    }
}

/// Filters yielded `i64` items from an underlying `Generator<A, i64>` using a predicate.
pub struct FilterGenerator<A> {
    pub inner: Generator<A, i64>;
    pub predicate: fn(i64): bool;
    pub skipped: usize;

    pub static fn new(inner: Generator<A, i64>, predicate: fn(i64): bool): FilterGenerator<A> {
        return FilterGenerator<A> {
            inner: inner,
            predicate: predicate,
            skipped: 0,
        };
    }

    pub fn deinit(*_) {
        _.inner.deinit();
    }

    pub fn next(*_): i64? {
        const pred = _.predicate;
        while (val := _.inner.next()) {
            if (pred(val)) {
                return val;
            }
            _.skipped += 1;
        }
        return null;
    }

    pub fn isDone(): bool {
        return _.inner.isDone();
    }

    pub fn collect(*_): CpVec<i64> {
        let out = CpVec<i64>.new();
        while (v := _.next()) {
            out.push(v);
        }
        return out;
    }
}

/// Chains two `Generator<A, T>` instances sequentially.
pub struct ChainGenerator<A, T> {
    pub first: Generator<A, T>;
    pub second: Generator<A, T>;
    pub on_second: bool;

    pub static fn new(first: Generator<A, T>, second: Generator<A, T>): ChainGenerator<A, T> {
        return ChainGenerator<A, T> {
            first: first,
            second: second,
            on_second: false,
        };
    }

    pub fn deinit(*_) {
        _.first.deinit();
        _.second.deinit();
    }

    pub fn next(*_): T? {
        if (!_.on_second) {
            if (v := _.first.next()) {
                return v;
            }
            _.on_second = true;
        }
        return _.second.next();
    }

    pub fn isDone(): bool {
        return _.on_second && _.second.isDone();
    }

    pub fn collect(*_): CpVec<T> {
        let out = CpVec<T>.new();
        while (v := _.next()) {
            out.push(v);
        }
        return out;
    }
}

/// Pair of values yielded by `ZipGenerator`.
pub struct ZipPair<T, U> {
    pub first: T;
    pub second: U;
}

/// Zips two generators together, stopping as soon as either generator completes.
pub struct ZipGenerator<A, T, U> {
    pub left: Generator<A, T>;
    pub right: Generator<A, U>;
    pub exhausted: bool;

    pub static fn new(left: Generator<A, T>, right: Generator<A, U>): ZipGenerator<A, T, U> {
        return ZipGenerator<A, T, U> {
            left: left,
            right: right,
            exhausted: false,
        };
    }

    pub fn deinit(*_) {
        _.left.deinit();
        _.right.deinit();
    }

    pub fn next(*_): ZipPair<T, U>? {
        if (_.exhausted) {
            return null;
        }
        const ma = _.left.next();
        let a: T = undefined;
        if (va := ma) {
            a = va;
        } else {
            _.exhausted = true;
            return null;
        }
        const mb = _.right.next();
        let b: U = undefined;
        if (vb := mb) {
            b = vb;
        } else {
            _.exhausted = true;
            return null;
        }
        return ZipPair<T, U> {
            first: a,
            second: b,
        };
    }

    pub fn isDone(): bool {
        return _.exhausted || _.left.isDone() || _.right.isDone();
    }
}

/// Enumerated item `(index, value)` produced by `EnumerateGenerator`.
pub struct EnumeratedItem<T> {
    pub index: usize;
    pub value: T;
}

/// Wraps a `Generator<A, T>` to yield `(index, value)` pairs.
pub struct EnumerateGenerator<A, T> {
    pub inner: Generator<A, T>;
    pub index: usize;

    pub static fn new(inner: Generator<A, T>): EnumerateGenerator<A, T> {
        return EnumerateGenerator<A, T> {
            inner: inner,
            index: 0,
        };
    }

    pub fn deinit(*_) {
        _.inner.deinit();
    }

    pub fn next(*_): EnumeratedItem<T>? {
        const val = _.inner.next() ?? return null;
        const idx = _.index;
        _.index += 1;
        return EnumeratedItem<T> {
            index: idx,
            value: val,
        };
    }

    pub fn isDone(): bool {
        return _.inner.isDone();
    }
}

/// Bi-directional producer/consumer channel connecting a sender and receiver generator.
pub struct GeneratorPipe<T> {
    pub queue: CpVec<T>;
    pub head: usize;
    pub closed: bool;
    pub total_sent: usize;
    pub total_received: usize;

    pub static fn new(): GeneratorPipe<T> {
        return GeneratorPipe<T> {
            queue: CpVec<T>.new(),
            head: 0,
            closed: false,
            total_sent: 0,
            total_received: 0,
        };
    }

    pub fn deinit(*_) {
        _.queue.deinit();
    }

    /// Sends a value into the pipe. Returns false if the pipe is closed.
    pub fn send(*_, val: T): bool {
        if (_.closed) {
            return false;
        }
        _.queue.push(val);
        _.total_sent += 1;
        return true;
    }

    /// Receives the next queued value, or `null` if empty.
    pub fn recv(*_): T? {
        if (_.head >= _.queue.len) {
            return null;
        }
        const item = _.queue.get(_.head);
        _.head += 1;
        _.total_received += 1;
        if (_.head == _.queue.len) {
            _.queue.clear();
            _.head = 0;
        }
        return item;
    }

    /// Closes the pipe against further sends.
    pub fn close(*_) {
        _.closed = true;
    }

    pub fn isClosed(): bool {
        return _.closed;
    }

    pub fn pending(): usize {
        if (_.head >= _.queue.len) {
            return 0;
        }
        return _.queue.len - _.head;
    }
}

/// Summary report produced by `auditAllTargetAbis()`.
pub struct AbiAuditReport {
    pub total_targets: usize;
    pub passed_targets: usize;
    pub failed_targets: usize;

    pub fn allPassed(): bool {
        return _.total_targets > 0 && _.failed_targets == 0;
    }
}

/// Self-checks call-frame initialization and stack alignment invariants across all 10 supported target ABIs.
pub fn auditAllTargetAbis(): AbiAuditReport {
    let stk = Stack.new(DEFAULT_STACK_SIZE);
    defer stk.deinit();

    let passed: usize = 0;
    let failed: usize = 0;
    let i: usize = 0;
    while (i < 10) {
        const arch = ALL_TARGET_ARCHS[i];
        const info = archAbiInfo(arch);
        const profile = archProfile(arch);
        const regs = buildCallFrameForArch(arch, 0x401000, 0x11, 0x22, stk);
        const check = validateCallFrame(regs, stk);
        if (check.valid && info.register_count > 0 && profile.min_frame_bytes >= 8) {
            passed += 1;
        } else {
            failed += 1;
        }
        i += 1;
    }
    return AbiAuditReport {
        total_targets: 10,
        passed_targets: passed,
        failed_targets: failed,
    };
}

/// Formats stack usage into a structured summary record.
pub struct StackHealthSummary {
    pub total_bytes: usize;
    pub used_bytes: usize;
    pub free_bytes: usize;
    pub exact_tracking: bool;
    pub healthy: bool;
}

/// Evaluates the health of a `Stack` given its current sentinel usage.
pub fn inspectStackHealth(stack: Stack): StackHealthSummary {
    const u = stack.usage();
    const total_b = u.totalBytes();
    const used_b = u.usedBytes();
    const free_b = u.freeWords() * WORD_SIZE;
    const healthy = stack.checkIntegrity() && !stack.overflowed;
    return StackHealthSummary {
        total_bytes: total_b,
        used_bytes: used_b,
        free_bytes: free_b,
        exact_tracking: u.exact,
        healthy: healthy,
    };
}

fn counter5Step(s: *Scope<i64, i64>): bool {
    const idx = s.nextStep();
    if (idx >= 5) {
        s.done();
        return false;
    }
    s.yieldWith(idx as i64);
    return idx + 1 < 5;
}

/// Convenience factory: creates a `Generator<i64, i64>` that emits numbers `0..5`.
pub fn makeCounter5Generator(): Generator<i64, i64> {
    return Gn.newScoped(counter5Step);
}
