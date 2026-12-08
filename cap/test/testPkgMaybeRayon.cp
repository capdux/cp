// Tests for maybe-rayon (crates.io/maybe-rayon@0.1.1)
const std = @import("std");
import {
    THREADS_ENABLED,
    ThreadPoolBuilder,
    ThreadPool,
    Scope,
    scope,
    scopeWith,
    JoinPair,
    ParSliceIter,
    ParSliceIterMut,
    ParChunksExact,
    parForEach,
    parMap,
} from "maybe-rayon";

fn computeA(): i32 {
    return 20;
}

fn computeB(): i32 {
    return 22;
}

fn addOne(x: i32): i32 {
    return x + 1;
}

fn addCtx(ctx: i32): i32 {
    return ctx * 2;
}

fn nestedTask(_: *Scope, acc: *i32) {
    acc.* += 5;
}

fn scopeTask(s: *Scope, acc: *i32) {
    acc.* += 10;
    s.spawnWith(*i32, acc, nestedTask);
}

fn scopeEntry(s: *Scope, acc: *i32): i32 {
    s.spawnWith(*i32, acc, scopeTask);
    return acc.*;
}

fn main(): !void {
    if (THREADS_ENABLED) return error.ExpectedSingleThreadMode;

    const pool = ThreadPoolBuilder.new().numThreads(4).build();
    if (pool.currentNumThreads() != 4) return error.WrongThreadCount;

    const r1 = pool.install(i32, computeA);
    if (r1 != 20) return error.InstallFailed;

    const r2 = pool.installWith(i32, i32, 21, addCtx);
    if (r2 != 42) return error.InstallWithFailed;

    const pair = JoinPair<i32, i32>.run(computeA, computeB);
    if (pair.first != 20 || pair.second != 22) return error.JoinFailed;

    const pair2 = JoinPair<i32, i32>.runWith(i32, i32, 5, addCtx, 7, addCtx);
    if (pair2.first != 10 || pair2.second != 14) return error.JoinWithFailed;

    let acc: i32 = 1;
    const scoped = scopeWith(*i32, i32, &acc, scopeEntry);
    if (scoped != 16 || acc != 16) return error.ScopeFailed;

    const data: [5]i32 = [1, 2, 3, 4, 5];
    let it = ParSliceIter<i32>.fromSlice(&data);
    let sum: i32 = 0;
    while (v := it.next()) {
        sum += v;
    }
    if (sum != 15) return error.ParIterFailed;

    let mdata: [3]i32 = [10, 20, 30];
    let mit = ParSliceIterMut<i32>.fromSlice(&mdata);
    while (p := mit.next()) {
        p.* *= 2;
    }
    if (mdata[0] != 20 || mdata[1] != 40 || mdata[2] != 60) return error.ParIterMutFailed;

    let chunks = ParChunksExact<i32>.fromSlice(&data, 2);
    if (chunks.len() != 2) return error.WrongChunkCount;
    const c1: []const i32 = chunks.next() ?? return error.MissingChunk1;
    const c2: []const i32 = chunks.next() ?? return error.MissingChunk2;
    if (chunks.next() != null) return error.UnexpectedChunk3;
    if (c1[0] != 1 || c1[1] != 2 || c2[0] != 3 || c2[1] != 4) return error.WrongChunkValues;
    const rem = chunks.remainder();
    if (rem.len != 1 || rem[0] != 5) return error.WrongRemainder;

    let mapped: [5]i32 = @splat(0);
    const n = parMap(i32, i32, &data, &mapped, addOne);
    if (n != 5 || mapped[0] != 2 || mapped[4] != 6) return error.ParMapFailed;
}
