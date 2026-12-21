// Multi-level LZ77 match finders (HashChain, Lazy lookahead, Dict-prefixed) and statistics.
// Mirrors crates.io/ruzstd/src/encoding/match_generator.rs.

const std = @import("std");
import { MAX_BLOCK_SIZE, Sequence } from "./blocks.cp";
import { BlockMatchResult } from "./encoder.cp";

/// Detailed statistics collected during LZ77 match finding.
pub struct MatchStats {
    input_bytes: usize,
    literal_bytes: usize,
    matched_bytes: usize,
    sequence_count: usize,
    repeat_offset_hits: usize,
    longest_match: usize,

    pub static fn zeroed(input_bytes: usize): MatchStats {
        return MatchStats {
            input_bytes: input_bytes,
            literal_bytes: 0,
            matched_bytes: 0,
            sequence_count: 0,
            repeat_offset_hits: 0,
            longest_match: 0,
        };
    }

    pub fn matchRatio(): f64 {
        if (_.input_bytes == 0) { return 0.0; }
        return @as(f64, @floatFromInt(_.matched_bytes)) / @as(f64, @floatFromInt(_.input_bytes));
    }
}

/// Configuration for the hash-chain / lazy LZ77 match finder.
pub struct MatchFinderConfig {
    hash_log: u5,
    chain_depth: usize,
    min_match: usize,
    lazy_matching: bool,
    max_window: usize,

    pub static fn fast(): MatchFinderConfig {
        return MatchFinderConfig {
            hash_log: 13,
            chain_depth: 4,
            min_match: 4,
            lazy_matching: false,
            max_window: MAX_BLOCK_SIZE,
        };
    }

    pub static fn balanced(): MatchFinderConfig {
        return MatchFinderConfig {
            hash_log: 14,
            chain_depth: 16,
            min_match: 4,
            lazy_matching: true,
            max_window: MAX_BLOCK_SIZE,
        };
    }

    pub static fn best(): MatchFinderConfig {
        return MatchFinderConfig {
            hash_log: 15,
            chain_depth: 48,
            min_match: 3,
            lazy_matching: true,
            max_window: MAX_BLOCK_SIZE,
        };
    }
}

fn hashBytes4(data: []const u8, pos: usize, shift: u5): usize {
    const v: u32 = @as(u32, data[pos]) |
        (@as(u32, data[pos + 1]) << 8) |
        (@as(u32, data[pos + 2]) << 16) |
        (@as(u32, data[pos + 3]) << 24);
    return @intCast((v *% 2654435761) >> shift);
}

/// Candidate match found at a position.
pub struct MatchCandidate {
    offset: usize,
    length: usize,
}

/// Hash-chain LZ77 match finder with optional lazy (+1) lookahead and repeat-offset preference.
pub struct HashChainMatchFinder {
    config: MatchFinderConfig,
    head: []u32,
    prev: []u32,
    window_mask: usize,
    stats: MatchStats,

    pub static fn init(alloc: std.mem.Allocator, config: MatchFinderConfig): !HashChainMatchFinder {
        const hash_size: usize = @as(usize, 1) << config.hash_log;
        let head = try unsafe { alloc.alloc(u32, hash_size) };
        errdefer { unsafe { alloc.free(head); } }
        @memset(head, 0xffff_ffff);

        const win_pow2: usize = MAX_BLOCK_SIZE;
        let prev = try unsafe { alloc.alloc(u32, win_pow2) };
        @memset(prev, 0xffff_ffff);

        return HashChainMatchFinder {
            config: config,
            head: head,
            prev: prev,
            window_mask: win_pow2 - 1,
            stats: MatchStats.zeroed(0),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.head.len > 0) { unsafe { alloc.free(_.head); } _.head = &.{}; }
        if (_.prev.len > 0) { unsafe { alloc.free(_.prev); } _.prev = &.{}; }
    }

    pub fn reset(*_) {
        @memset(_.head, 0xffff_ffff);
        @memset(_.prev, 0xffff_ffff);
        _.stats = MatchStats.zeroed(0);
    }

    pub fn getStats(): MatchStats {
        return _.stats;
    }

    fn insertPos(*_, data: []const u8, pos: usize, hshift: u5): u32 {
        const h = hashBytes4(data, pos, hshift);
        const old_head = _.head[h];
        _.prev[pos & _.window_mask] = old_head;
        _.head[h] = @intCast(pos);
        return old_head;
    }

    fn findBestAt(data: []const u8, pos: usize, first_cand: u32): MatchCandidate? {
        let best_len: usize = _.config.min_match - 1;
        let best_off: usize = 0;
        let cur = first_cand;
        let steps: usize = 0;

        while (cur != 0xffff_ffff and steps < _.config.chain_depth) {
            const cand: usize = @as(usize, cur);
            if (cand >= pos) { break; }
            const dist = pos - cand;
            if (dist > _.config.max_window) { break; }

            if (data[cand] == data[pos] and data[cand + 1] == data[pos + 1] and data[cand + 2] == data[pos + 2]) {
                let mlen: usize = 3;
                while (pos + mlen < data.len and data[cand + mlen] == data[pos + mlen] and mlen < 65536) {
                    mlen += 1;
                }
                if (mlen > best_len) {
                    best_len = mlen;
                    best_off = dist;
                    if (mlen >= 256) { break; }
                }
            }
            cur = _.prev[cand & _.window_mask];
            steps += 1;
        }

        if (best_len >= _.config.min_match and best_off > 0) {
            return MatchCandidate { offset: best_off, length: best_len };
        }
        return null;
    }

    /// Run hash-chain + optional lazy LZ77 matching across `block`.
    pub fn findMatches(
        *_,
        alloc: std.mem.Allocator,
        block: []const u8,
        repeat_offsets: *[3]u32,
    ): !BlockMatchResult {
        _.reset();
        _.stats = MatchStats.zeroed(block.len);

        let res = BlockMatchResult.empty();
        errdefer res.deinit(alloc);

        if (block.len < 8) {
            try res.literals.appendSlice(alloc, block);
            _.stats.literal_bytes = block.len;
            return res;
        }

        const hshift: u5 = @intCast(32 - @as(u6, _.config.hash_log));
        let anchor: usize = 0;
        let pos: usize = 0;
        const limit: usize = block.len - 4;

        while (pos < limit) {
            const first_cand = _.insertPos(block, pos, hshift);
            const best_opt = _.findBestAt(block, pos, first_cand);
            if (best := best_opt) {
                let chosen = best;
                let chosen_pos = pos;

                // Optional lazy lookahead at pos + 1
                if (_.config.lazy_matching and pos + 1 < limit and chosen.length < 128) {
                    const next_cand = _.insertPos(block, pos + 1, hshift);
                    if (lazy := _.findBestAt(block, pos + 1, next_cand)) {
                        if (lazy.length > chosen.length + 1) {
                            chosen = lazy;
                            chosen_pos = pos + 1;
                        }
                    }
                }

                const ll_len = chosen_pos - anchor;
                if (ll_len > 0) {
                    try res.literals.appendSlice(alloc, block[anchor..chosen_pos]);
                    _.stats.literal_bytes += ll_len;
                }

                const actual_off: u32 = @intCast(chosen.offset);
                const enc_of = encodeRepOff(actual_off, @intCast(ll_len), repeat_offsets);
                if (enc_of <= 3) {
                    _.stats.repeat_offset_hits += 1;
                }

                try res.sequences.append(alloc, Sequence {
                    ll: @intCast(ll_len),
                    ml: @intCast(chosen.length),
                    of: enc_of,
                });

                _.stats.matched_bytes += chosen.length;
                _.stats.sequence_count += 1;
                if (chosen.length > _.stats.longest_match) {
                    _.stats.longest_match = chosen.length;
                }

                // Insert skipped positions into hash chain (up to 8 steps for speed)
                const end_pos = chosen_pos + chosen.length;
                let fill = chosen_pos + 1;
                const fill_cap = if (chosen_pos + 8 < end_pos) chosen_pos + 8 else end_pos;
                while (fill < fill_cap and fill < limit) {
                    * = _.insertPos(block, fill, hshift);
                    fill += 1;
                }

                pos = end_pos;
                anchor = pos;
                continue;
            }
            pos += 1;
        }

        if (anchor < block.len) {
            try res.literals.appendSlice(alloc, block[anchor..]);
            _.stats.literal_bytes += block.len - anchor;
        }
        return res;
    }
}

fn encodeRepOff(actual_off: u32, ll: u32, reps: *[3]u32): u32 {
    if (ll > 0) {
        if (actual_off == reps[0]) { return 1; }
        if (actual_off == reps[1]) { reps[1] = reps[0]; reps[0] = actual_off; return 2; }
        if (actual_off == reps[2]) { reps[2] = reps[1]; reps[1] = reps[0]; reps[0] = actual_off; return 3; }
    } else {
        if (actual_off == reps[1]) { reps[1] = reps[0]; reps[0] = actual_off; return 1; }
        if (actual_off == reps[2]) { reps[2] = reps[1]; reps[1] = reps[0]; reps[0] = actual_off; return 2; }
        if (reps[0] > 1 and actual_off == reps[0] - 1) {
            reps[2] = reps[1]; reps[1] = reps[0]; reps[0] = actual_off; return 3;
        }
    }
    reps[2] = reps[1];
    reps[1] = reps[0];
    reps[0] = actual_off;
    return actual_off + 3;
}
