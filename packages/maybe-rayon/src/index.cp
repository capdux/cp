// Source: crates.io/maybe-rayon@0.1.1 (https://github.com/shssoichiro/maybe-rayon, MIT) | Upstream LOC: 144 -> CP LOC: 163 (113.2%)
// Single-threaded facade matching rayon's ThreadPoolBuilder, ThreadPool, Scope,
// join, ParallelIterator, and ParallelSlice APIs.

const std = @import("std");

pub const THREADS_ENABLED: bool = false;

pub struct ThreadPoolBuilder {
    pub requested_threads: usize,

    pub static fn new(): ThreadPoolBuilder {
        return ThreadPoolBuilder{ requested_threads: 1 };
    }

    pub static fn default(): ThreadPoolBuilder {
        return ThreadPoolBuilder.new();
    }

    pub fn numThreads(num_threads: usize): ThreadPoolBuilder {
        const count: usize = if (num_threads == 0) 1 else num_threads;
        return ThreadPoolBuilder{ requested_threads: count };
    }

    pub fn build(): ThreadPool {
        return ThreadPool{ threads: _.requested_threads };
    }
}

pub struct ThreadPool {
    pub threads: usize,

    pub fn install(comptime R: type, op: fn(): R): R {
        return op();
    }

    pub fn installWith(comptime Ctx: type, comptime R: type, ctx: Ctx, op: fn(Ctx): R): R {
        return op(ctx);
    }

    pub fn currentNumThreads(): usize {
        return _.threads;
    }
}

pub struct Scope {
    pub spawned: usize,

    pub static fn new(): Scope {
        return Scope{ spawned: 0 };
    }

    pub fn spawn(*_, body: fn(*Scope)) {
        _.spawned += 1;
        body(_);
    }

    pub fn spawnWith(*_, comptime Ctx: type, ctx: Ctx, body: fn(*Scope, Ctx)) {
        _.spawned += 1;
        body(_, ctx);
    }
}

pub fn scope(comptime R: type, op: fn(*Scope): R): R {
    let s = Scope.new();
    return op(&s);
}

pub fn scopeWith(comptime Ctx: type, comptime R: type, ctx: Ctx, op: fn(*Scope, Ctx): R): R {
    let s = Scope.new();
    return op(&s, ctx);
}

pub struct JoinPair<RA, RB> {
    pub first: RA,
    pub second: RB,

    pub static fn run(oper_a: fn(): RA, oper_b: fn(): RB): JoinPair<RA, RB> {
        return JoinPair<RA, RB>{ first: oper_a(), second: oper_b() };
    }

    pub static fn runWith(comptime CA: type, comptime CB: type, ctx_a: CA, oper_a: fn(CA): RA, ctx_b: CB, oper_b: fn(CB): RB): JoinPair<RA, RB> {
        return JoinPair<RA, RB>{ first: oper_a(ctx_a), second: oper_b(ctx_b) };
    }
}

pub struct ParSliceIter<T> {
    pub slice: []const T,
    pub index: usize,

    pub static fn fromSlice(slice: []const T): ParSliceIter<T> {
        return ParSliceIter<T>{ slice: slice, index: 0 };
    }

    pub fn next(*_): T? {
        if (_.index >= _.slice.len) return null;
        const item = _.slice[_.index];
        _.index += 1;
        return item;
    }

    pub fn len(): usize {
        return _.slice.len - _.index;
    }
}

pub struct ParSliceIterMut<T> {
    pub slice: []T,
    pub index: usize,

    pub static fn fromSlice(slice: []T): ParSliceIterMut<T> {
        return ParSliceIterMut<T>{ slice: slice, index: 0 };
    }

    pub fn next(*_): (*T)? {
        if (_.index >= _.slice.len) return null;
        const ptr = &_.slice[_.index];
        _.index += 1;
        return ptr;
    }

    pub fn len(): usize {
        return _.slice.len - _.index;
    }
}

pub struct ParChunksExact<T> {
    pub slice: []const T,
    pub chunk_size: usize,
    pub offset: usize,

    pub static fn fromSlice(slice: []const T, chunk_size: usize): ParChunksExact<T> {
        return ParChunksExact<T>{ slice: slice, chunk_size: chunk_size, offset: 0 };
    }

    pub fn next(*_): ([]const T)? {
        if (_.chunk_size == 0 || _.offset + _.chunk_size > _.slice.len) return null;
        const chunk = _.slice[_.offset .. _.offset + _.chunk_size];
        _.offset += _.chunk_size;
        return chunk;
    }

    pub fn remainder(): []const T {
        if (_.chunk_size == 0) return _.slice[_.offset.._.slice.len];
        const rem_start = (_.slice.len / _.chunk_size) * _.chunk_size;
        return _.slice[rem_start.._.slice.len];
    }

    pub fn len(): usize {
        if (_.chunk_size == 0) return 0;
        return (_.slice.len - _.offset) / _.chunk_size;
    }
}

pub fn parForEach(comptime T: type, slice: []const T, f: fn(T)) {
    for (i of 0..slice.len) f(slice[i]);
}

pub fn parMap(comptime T: type, comptime U: type, slice: []const T, out: []U, f: fn(T): U): usize {
    const n = if (slice.len < out.len) slice.len else out.len;
    for (i of 0..n) out[i] = f(slice[i]);
    return n;
}
