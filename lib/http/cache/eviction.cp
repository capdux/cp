// Source: Absorbed and extended from /data/dev/capsurf/_ref/moli/moli-http-cache/src/eviction.rs | Synced: 2026-12-03
// packages/http-cache/src/eviction.cp — LRU capacity eviction engine with active-writer protection & hysteresis watermarks.

const std = @import("std");
import { ManagedVec } from "cap:col";
import { CacheError, satAddU64, satSubU64 } from "./types.cp";

/// One evictable cache entry descriptor for LRU ordering.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct EvictionCandidate {
    pub index: usize,
    pub last_used_at_unix_ms: u64,
    pub size_bytes: u64,
    pub protected: bool,
}

/// Result of an LRU pruning pass.
pub struct EvictionPlan {
    pub evict_indices: []usize,
    pub remaining_bytes: u64,
    pub evicted_bytes: u64,
}

/// Computes the list of entry indices to evict so that total size drops from above `max_bytes`
/// down to `trim_target_bytes`, never evicting `protected` entries and evicting oldest
/// `last_used_at_unix_ms` entries first.
pub fn planLruEviction(
    alloc: std.mem.Allocator,
    candidates: []const EvictionCandidate,
    max_bytes: u64,
    trim_target_bytes: u64,
): EvictionPlan ! CacheError {
    let total_size: u64 = 0;
    let i: usize = 0;
    while (i < candidates.len) {
        total_size = satAddU64(total_size, candidates[i].size_bytes);
        i += 1;
    }

    if (total_size <= max_bytes) {
        const empty = unsafe { alloc.alloc(usize, 0) } catch return CacheError.OutOfMemory;
        return EvictionPlan{
            evict_indices: empty,
            remaining_bytes: total_size,
            evicted_bytes: 0,
        };
    }

    // Copy candidates and sort by (protected ASC, last_used_at_unix_ms ASC)
    let sorted_vec = ManagedVec<EvictionCandidate>.init(alloc);
    sorted_vec.reserve(candidates.len) catch return CacheError.OutOfMemory;
    let k: usize = 0;
    while (k < candidates.len) {
        sorted_vec.appendAssumeCapacity(candidates[k]);
        k += 1;
    }
    let sorted = sorted_vec.asMutSlice();

    // Insertion sort (deterministic, stable, zero recursion)
    let a: usize = 1;
    while (a < sorted.len) {
        const key_item = sorted[a];
        let b: usize = a;
        while (b > 0 && candidateComesBefore(key_item, sorted[b - 1])) {
            sorted[b] = sorted[b - 1];
            b -= 1;
        }
        sorted[b] = key_item;
        a += 1;
    }

    let evict = ManagedVec<usize>.init(alloc);

    let remaining = total_size;
    let evicted: u64 = 0;
    let idx: usize = 0;
    while (idx < sorted.len) {
        if (remaining <= trim_target_bytes) break;
        if (sorted[idx].protected) {
            idx += 1;
            continue;
        }
        evict.push(sorted[idx].index) catch return CacheError.OutOfMemory;
        remaining = satSubU64(remaining, sorted[idx].size_bytes);
        evicted = satAddU64(evicted, sorted[idx].size_bytes);
        idx += 1;
    }

    const owned = unsafe { alloc.dupe(usize, evict.asSlice()) } catch return CacheError.OutOfMemory;
    return EvictionPlan{
        evict_indices: owned,
        remaining_bytes: remaining,
        evicted_bytes: evicted,
    };
}

fn candidateComesBefore(a: EvictionCandidate, b: EvictionCandidate): bool {
    if (a.protected != b.protected) {
        return !a.protected;
    }
    if (a.last_used_at_unix_ms != b.last_used_at_unix_ms) {
        return a.last_used_at_unix_ms < b.last_used_at_unix_ms;
    }
    return a.index < b.index;
}
