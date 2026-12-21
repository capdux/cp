// Histogram diff algorithm (optimized patience-diff variant with pooled
// occurrence lists and automatic fallback to Myers on pathological inputs).
// Ported from imara-diff (src/histogram.rs, src/histogram/lcs.rs,
// src/histogram/list_pool.rs).

const std = @import("std");
import { ManagedVec } from "cap:col";

import { Token } from "./intern.cp";
import * as myers from "./myers.cp";

/// Maximum occurrence chain length tracked per token before falling back to Myers.
pub const MAX_CHAIN_LEN: u32 = 63;

/// Size classes are powers of two starting at 4 (`4 << sclass`).
const SizeClass = u8;

fn sclassSize(sclass: SizeClass): usize {
    return @as(usize, 4) << @as(u6, @intCast(sclass));
}

fn sclassForLength(len: u32): SizeClass {
    const lz: u32 = @clz(len | 3);
    return @intCast(30 - lz);
}

fn isSclassMaxLength(len: u32): bool {
    return len > 3 and std.math.isPowerOfTwo(len);
}

const MAX_SIZE_CLASS: SizeClass = 4; // sclassForLength(62) == 4 (block size 64)
const NUM_SIZE_CLASS: usize = @as(usize, MAX_SIZE_CLASS) + 1;

/// Compact generational handle into a `ListPool`.
struct ListHandle {
    index: u32,
    generation: u32,
    len_val: u32,

    pub static fn default(): ListHandle {
        return ListHandle {
            index: 0,
            generation: 0,
            len_val: 0,
        };
    }

    /// Number of active elements in this list for the current pool generation.
    pub fn len(pool: *const ListPool): u32 {
        if (_.generation == pool.generation) {
            return _.len_val;
        }
        return 0;
    }

    /// Return the occurrence list as a slice. For length 1, points directly
    /// to `_.index` inline without touching `pool.data`.
    pub fn asSlice(*_, pool: *const ListPool): []const u32 {
        const count = _.len(pool);
        if (count == 0) {
            return &.{};
        }
        if (count == 1) {
            return @as(*const [1]u32, &_.index)[0..1];
        }
        const idx: usize = @as(usize, _.index);
        return pool.data.items[idx..idx + @as(usize, count)];
    }

    /// Append a token position to the list, growing in the pool if needed.
    /// Entries beyond `MAX_CHAIN_LEN` are ignored (triggering Myers fallback).
    pub fn push(*_, element: u32, pool: *ListPool): !void {
        const count = _.len(pool);
        if (count == 0) {
            _.generation = pool.generation;
            _.index = element;
            _.len_val = 1;
        } else if (count == 1) {
            const block = try pool.allocBlock(0);
            pool.data.items[block] = _.index;
            pool.data.items[block + 1] = element;
            _.index = @intCast(block);
            _.len_val = 2;
        } else if (count <= MAX_CHAIN_LEN) {
            let block: usize = @as(usize, _.index);
            if (isSclassMaxLength(count)) {
                const sclass = sclassForLength(count);
                block = try pool.reallocBlock(block, sclass - 1, sclass, @as(usize, count));
                _.index = @intCast(block);
            }
            pool.data.items[block + @as(usize, count)] = element;
            _.len_val += 1;
        }
    }
}

/// Arena-like LIFO pool storing small `u32` occurrence lists in power-of-two
/// size classes with free lists and O(1) generational clear.
struct ListPool {
    alloc: std.mem.Allocator,
    data: std.ArrayList(u32),
    free_lists: [NUM_SIZE_CLASS]u32,
    generation: u32,

    pub static fn init(alloc: std.mem.Allocator, capacity: u32): !ListPool {
        let data = ManagedVec<u32>.init(alloc);
        try data.reserve(@as(usize, capacity));
        let free_lists: [NUM_SIZE_CLASS]u32 = undefined;
        for (i of 0..NUM_SIZE_CLASS) {
            free_lists[i] = std.math.maxInt(u32);
        }
        return ListPool {
            alloc: alloc,
            data: data,
            free_lists: free_lists,
            generation: 1,
        };
    }

    pub fn deinit(*_) {
        _.data.deinit(_.alloc);
    }

    /// Reset all lists in O(1) by advancing the pool generation counter.
    pub fn clear(*_) {
        _.data.clearRetainingCapacity();
        for (i of 0..NUM_SIZE_CLASS) {
            _.free_lists[i] = std.math.maxInt(u32);
        }
        _.generation +%= 1;
        if (_.generation == 0) {
            _.generation = 1;
        }
    }

    fn allocBlock(*_, sclass: SizeClass): !usize {
        const sc: usize = @as(usize, sclass);
        const head = _.free_lists[sc];
        if (head == std.math.maxInt(u32)) {
            const offset = _.data.items.len;
            const sz = sclassSize(sclass);
            try _.data.appendNTimes(_.alloc, std.math.maxInt(u32), sz);
            return offset;
        } else {
            _.free_lists[sc] = _.data.items[@as(usize, head)];
            return @as(usize, head);
        }
    }

    fn freeBlock(*_, block: usize, sclass: SizeClass) {
        const sc: usize = @as(usize, sclass);
        _.data.items[block] = _.free_lists[sc];
        _.free_lists[sc] = @intCast(block);
    }

    fn reallocBlock(
        *_,
        block: usize,
        from_sclass: SizeClass,
        to_sclass: SizeClass,
        elems_to_copy: usize,
    ): !usize {
        const new_block = try _.allocBlock(to_sclass);
        for (i of 0..elems_to_copy) {
            _.data.items[new_block + i] = _.data.items[block + i];
        }
        _.freeBlock(block, from_sclass);
        return new_block;
    }
}

/// Longest common substring anchor discovered by `LcsSearch`.
struct Lcs {
    before_start: u32,
    after_start: u32,
    len: u32,

    pub static fn default(): Lcs {
        return Lcs { before_start: 0, after_start: 0, len: 0 };
    }
}

/// State machine scanning `after` against the histogram of `before` to find the
/// lowest-frequency longest common substring.
struct LcsSearch {
    lcs: Lcs,
    min_occurrences: u32,
    found_cs: bool,

    pub static fn init(): LcsSearch {
        return LcsSearch {
            lcs: Lcs.default(),
            min_occurrences: MAX_CHAIN_LEN + 1,
            found_cs: false,
        };
    }

    fn success(): bool {
        return !_.found_cs or _.min_occurrences <= MAX_CHAIN_LEN;
    }

    fn run(*_, before: []const Token, after: []const Token, hist: *Histogram) {
        let pos: u32 = 0;
        while (@as(usize, pos) < after.len) {
            const token = after[@as(usize, pos)];
            const occ = hist.numTokenOccurrences(token);
            if (occ != 0) {
                _.found_cs = true;
                if (occ <= _.min_occurrences) {
                    pos = _.updateLcs(pos, token, hist, before, after);
                    continue;
                }
            }
            pos += 1;
        }
        hist.clear();
    }

    fn updateLcs(
        *_,
        after_pos: u32,
        token: Token,
        hist: *Histogram,
        before: []const Token,
        after: []const Token,
    ): u32 {
        let next_token_idx2 = after_pos + 1;
        const occ_slice = hist.tokenOccurrences(token);
        let occ_idx: usize = 0;
        let token_idx1 = occ_slice[occ_idx];
        occ_idx += 1;

        while (true) {
            let occurrences = hist.numTokenOccurrences(token);
            let start1 = token_idx1;
            let start2 = after_pos;

            while (start1 > 0 and start2 > 0) {
                if (before[@as(usize, start1 - 1)].id == after[@as(usize, start2 - 1)].id) {
                    start1 -= 1;
                    start2 -= 1;
                    const new_occ = hist.numTokenOccurrences(before[@as(usize, start1)]);
                    if (new_occ < occurrences) {
                        occurrences = new_occ;
                    }
                } else {
                    break;
                }
            }

            let end1 = token_idx1 + 1;
            let end2 = after_pos + 1;
            while (@as(usize, end1) < before.len and @as(usize, end2) < after.len) {
                if (before[@as(usize, end1)].id == after[@as(usize, end2)].id) {
                    const new_occ = hist.numTokenOccurrences(before[@as(usize, end1)]);
                    if (new_occ < occurrences) {
                        occurrences = new_occ;
                    }
                    end1 += 1;
                    end2 += 1;
                } else {
                    break;
                }
            }

            if (next_token_idx2 < end2) {
                next_token_idx2 = end2;
            }

            const span_len = end2 - start2;
            if (_.lcs.len < span_len or _.min_occurrences > occurrences) {
                _.min_occurrences = occurrences;
                _.lcs = Lcs {
                    before_start: start1,
                    after_start: start2,
                    len: span_len,
                };
            }

            let found_next = false;
            while (occ_idx < occ_slice.len) {
                const candidate = occ_slice[occ_idx];
                occ_idx += 1;
                if (candidate > end1) {
                    token_idx1 = candidate;
                    found_next = true;
                    break;
                }
            }
            if (!found_next) {
                break;
            }
        }

        return next_token_idx2;
    }
}

fn findLcs(before: []const Token, after: []const Token, hist: *Histogram): Lcs? {
    let search = LcsSearch.init();
    search.run(before, after, hist);
    if (search.success()) {
        return search.lcs;
    }
    return null;
}

/// Histogram diff engine state.
struct Histogram {
    alloc: std.mem.Allocator,
    token_occurrences: []ListHandle,
    pool: ListPool,

    pub static fn init(alloc: std.mem.Allocator, num_buckets: u32): !Histogram {
        const count: usize = @as(usize, num_buckets);
        let handles = try unsafe { alloc.alloc(ListHandle, count) };
        for (i of 0..count) {
            handles[i] = ListHandle.default();
        }
        errdefer { unsafe { alloc.free(handles); } }
        let pool = try ListPool.init(alloc, 2 * num_buckets);
        return Histogram {
            alloc: alloc,
            token_occurrences: handles,
            pool: pool,
        };
    }

    pub fn deinit(*_) {
        unsafe { _.alloc.free(_.token_occurrences); }
        _.pool.deinit();
    }

    fn clear(*_) {
        _.pool.clear();
    }

    fn tokenOccurrences(*_, token: Token): []const u32 {
        return _.token_occurrences[@as(usize, token.id)].asSlice(&_.pool);
    }

    fn numTokenOccurrences(*_, token: Token): u32 {
        return _.token_occurrences[@as(usize, token.id)].len(&_.pool);
    }

    fn populate(*_, file: []const Token): !void {
        for (i of 0..file.len) {
            const tok = file[i];
            try _.token_occurrences[@as(usize, tok.id)].push(@intCast(i), &_.pool);
        }
    }

    fn run(
        *_,
        init_before: []const Token,
        init_after: []const Token,
        init_removed: []bool,
        init_added: []bool,
    ): !void {
        let before = init_before;
        let after = init_after;
        let removed = init_removed;
        let added = init_added;

        while (true) {
            if (before.len == 0) {
                @memset(added, true);
                return;
            } else if (after.len == 0) {
                @memset(removed, true);
                return;
            }

            try _.populate(before);
            if (lcs := findLcs(before, after, _)) {
                if (lcs.len == 0) {
                    @memset(added, true);
                    @memset(removed, true);
                    return;
                }
                const bs: usize = @as(usize, lcs.before_start);
                const as_: usize = @as(usize, lcs.after_start);
                try _.run(before[0..bs], after[0..as_], removed[0..bs], added[0..as_]);

                const before_end: usize = bs + @as(usize, lcs.len);
                const after_end: usize = as_ + @as(usize, lcs.len);
                before = before[before_end..];
                removed = removed[before_end..];
                after = after[after_end..];
                added = added[after_end..];
            } else {
                // Pathological highly repetitive input: fall back to Myers.
                try myers.diff(_.alloc, before, after, removed, added, false);
                return;
            }
        }
    }
}

/// Run Histogram diff on `before` and `after`, marking changed positions in
/// `removed` and `added`.
pub fn diff(
    alloc: std.mem.Allocator,
    before: []const Token,
    after: []const Token,
    removed: []bool,
    added: []bool,
    num_tokens: u32,
): !void {
    let hist = try Histogram.init(alloc, num_tokens);
    defer hist.deinit();
    try hist.run(before, after, removed, added);
}
