const std = @import("std");
import { ManagedVec } from "cap:col";

import { SWRError, RevalidateEvent } from "./constants";
import { SWRCache } from "./cache";

pub const FetchOutcome = struct {
    pub ok: bool,
    pub data: []const u8,
    pub errorMsg: []const u8,

    pub static fn success(data: []const u8): FetchOutcome {
        return FetchOutcome{ ok: true, data: data, errorMsg: "" };
    }

    pub static fn failure(errMsg: []const u8): FetchOutcome {
        return FetchOutcome{ ok: false, data: "", errorMsg: errMsg };
    }
};

pub const FetcherFn = *const fn (std.mem.Allocator, []const u8) FetchOutcome;
pub const KeyFilterFn = *const fn ([]const u8) bool;
pub const PopulateTransformFn = *const fn (std.mem.Allocator, []const u8, []const u8) []u8;

pub const MutatorOptions = struct {
    pub revalidate: bool = true,
    pub populateCache: bool = true,
    pub optimisticData: ([]const u8)? = null,
    pub rollbackOnError: bool = true,
    pub throwOnError: bool = true,
    pub populateTransform: PopulateTransformFn? = null,
};

pub const MutateResult = struct {
    pub ok: bool,
    pub data: ([]u8)?,
    pub errorMsg: ([]u8)?,
    pub rolledBack: bool,
    pub revalidated: bool,
    pub populated: bool,
    pub skippedByRace: bool,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (d := _.data) unsafe { alloc.free(d); }
        if (e := _.errorMsg) unsafe { alloc.free(e); }
    }
};

pub fn internalMutate(
    cache: *SWRCache,
    key: []const u8,
    nextData: ([]const u8)?,
    mutator: FetcherFn?,
    revalidator: FetcherFn?,
    opts: MutatorOptions,
    nowMs: u64,
): !MutateResult {
    if (key.len == 0) {
        return MutateResult{
            ok: false,
            data: null,
            errorMsg: try unsafe { cache.alloc.dupe(u8, "empty key") },
            rolledBack: false,
            revalidated: false,
            populated: false,
            skippedByRace: false,
        };
    }

    // Snapshot previous data for rollback
    let prevData: ([]u8)? = null;
    if (existing := cache.getData(key)) {
        prevData = try unsafe { cache.alloc.dupe(u8, existing) };
    }
    defer {
        if (pd := prevData) unsafe { cache.alloc.free(pd); }
    }

    const beforeMutationTs = cache.nextTimestamp();
    try cache.setMutationStamp(key, beforeMutationTs, 0);

    // 1. Apply optimisticData immediately if provided
    let hasOptimistic = false;
    if (optData := opts.optimisticData) {
        hasOptimistic = true;
        try cache.set(key, optData, null, opts.revalidate, false, nowMs);
    }

    // 2. Resolve mutation value (direct data or mutator fn)
    let resolvedData: ([]u8)? = null;
    let resolvedErr: ([]u8)? = null;
    let hadError = false;

    if (mutFn := mutator) {
        const outcome = mutFn(cache.alloc, key);
        if (outcome.ok) {
            resolvedData = try unsafe { cache.alloc.dupe(u8, outcome.data) };
        } else {
            hadError = true;
            resolvedErr = try unsafe { cache.alloc.dupe(u8, outcome.errorMsg) };
        }
    } else if (nd := nextData) {
        resolvedData = try unsafe { cache.alloc.dupe(u8, nd) };
    }

    // 3. Race-condition check: if another mutation started after beforeMutationTs, discard
    if (stamp := cache.getMutationStamp(key)) {
        if (stamp.startTs != beforeMutationTs) {
            if (rd := resolvedData) unsafe { cache.alloc.free(rd); }
            if (re := resolvedErr) unsafe { cache.alloc.free(re); }
            return MutateResult{
                ok: !hadError,
                data: null,
                errorMsg: null,
                rolledBack: false,
                revalidated: false,
                populated: false,
                skippedByRace: true,
            };
        }
    }

    const afterMutationTs = cache.nextTimestamp();
    try cache.setMutationStamp(key, beforeMutationTs, afterMutationTs);

    // 4. Error & Rollback handling
    if (hadError) {
        let rolledBack = false;
        if (hasOptimistic && opts.rollbackOnError) {
            const restoreSlice: ([]const u8)? = if (prevData != null) prevData.? else null;
            try cache.set(key, restoreSlice, null, false, false, nowMs);
            rolledBack = true;
        }
        if (opts.throwOnError) {
            if (re := resolvedErr) unsafe { cache.alloc.free(re); }
            return SWRError.MutationFailed;
        }
        return MutateResult{
            ok: false,
            data: null,
            errorMsg: resolvedErr,
            rolledBack: rolledBack,
            revalidated: false,
            populated: false,
            skippedByRace: false,
        };
    }

    // 5. Populate cache
    let populated = false;
    if (opts.populateCache) {
        if (rd := resolvedData) {
            if (tf := opts.populateTransform) {
                const prevSlice: []const u8 = if (prevData != null) prevData.? else "";
                const transformed = tf(cache.alloc, rd, prevSlice);
                defer { unsafe { cache.alloc.free(transformed); } }
                try cache.set(key, transformed, null, false, false, nowMs);
            } else {
                try cache.set(key, rd, null, false, false, nowMs);
            }
            populated = true;
        }
    }

    // 6. Revalidate if requested
    let revalidated = false;
    if (opts.revalidate) {
        cache.clearFlight(key);
        cache.broadcastEvent(.mutate);
        if (revFn := revalidator) {
            const revOut = revFn(cache.alloc, key);
            if (revOut.ok) {
                try cache.set(key, revOut.data, null, false, false, nowMs);
                if (rd := resolvedData) unsafe { cache.alloc.free(rd); }
                resolvedData = try unsafe { cache.alloc.dupe(u8, revOut.data) };
                revalidated = true;
            } else {
                const curData = cache.getData(key);
                try cache.set(key, curData, revOut.errorMsg, false, false, nowMs);
                revalidated = true;
            }
        }
    }

    return MutateResult{
        ok: true,
        data: resolvedData,
        errorMsg: null,
        rolledBack: false,
        revalidated: revalidated,
        populated: populated,
        skippedByRace: false,
    };
}

pub fn mutateByFilter(
    cache: *SWRCache,
    predicate: *const fn ([]const u8) bool,
    nextData: ([]const u8)?,
    revalidator: FetcherFn?,
    opts: MutatorOptions,
    nowMs: u64,
): !usize {
    let matchedKeys = ManagedVec<[]u8>.init(cache.alloc);
    defer {
        for (k of matchedKeys.items) unsafe { cache.alloc.free(k); }
        matchedKeys.deinit();
    }

    for (entry of cache.entries.items) {
        if (predicate(entry.key)) {
            try matchedKeys.push(try unsafe { cache.alloc.dupe(u8, entry.key) });
        }
    }

    let count: usize = 0;
    for (k of matchedKeys.items) {
        let res = try internalMutate(cache, k, nextData, null, revalidator, opts, nowMs);
        res.deinit(cache.alloc);
        count += 1;
    }
    return count;
}
