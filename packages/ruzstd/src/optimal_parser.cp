// Dynamic-programming Optimal LZ77 Parser and bit-cost model for high-ratio Zstd compression.
// Mirrors advanced match-selection passes in crates.io/ruzstd/src/encoding/.

const std = @import("std");
import { ManagedVec } from "cap:col";

import {
    MAX_BLOCK_SIZE,
    Sequence,
    LL_EXTRA_BITS,
    ML_EXTRA_BITS,
    llToCode,
    mlToCode,
    ofToCode,
} from "./blocks.cp";
import { BlockMatchResult } from "./encoder.cp";

/// Bit-cost model estimating RFC 8878 encoded bits for literals, match lengths, and offsets.
pub struct PriceModel {
    lit_cost_bits: [256]u16,
    base_seq_overhead: u16,

    /// Build a uniform 8-bit-per-literal price model.
    pub static fn uniform(): PriceModel {
        let costs: [256]u16 = undefined;
        let i: usize = 0;
        while (i < 256) {
            costs[i] = 8 * 8; // fixed-point 1/8th bit precision (64 = 8.0 bits)
            i += 1;
        }
        return PriceModel {
            lit_cost_bits: costs,
            base_seq_overhead: 16 * 8,
        };
    }

    /// Build an entropy-weighted price model from byte frequencies in `sample`.
    pub static fn fromSample(sample: []const u8): PriceModel {
        if (sample.len == 0) {
            return PriceModel.uniform();
        }
        let freq: [256]u32 = undefined;
        let i: usize = 0;
        while (i < 256) { freq[i] = 0; i += 1; }
        for (b of sample) { freq[b] += 1; }

        const total_log: u32 = log2Approx(@intCast(sample.len));
        let costs: [256]u16 = undefined;
        i = 0;
        while (i < 256) {
            if (freq[i] == 0) {
                costs[i] = 11 * 8;
            } else {
                const sym_log = log2Approx(freq[i]);
                let bits: u32 = if (total_log > sym_log) total_log - sym_log else 1;
                if (bits < 1) { bits = 1; }
                if (bits > 11) { bits = 11; }
                costs[i] = @intCast(bits * 8);
            }
            i += 1;
        }
        return PriceModel {
            lit_cost_bits: costs,
            base_seq_overhead: 12 * 8,
        };
    }

    pub fn literalCost(b: u8): u32 {
        return @as(u32, _.lit_cost_bits[b]);
    }

    pub fn sequenceCost(ll: u32, ml: u32, offset: u32, is_repeat: bool): u32 {
        const ll_c = llToCode(ll);
        const ml_c = mlToCode(ml);
        const of_bits: u32 = if (is_repeat) 2 else @as(u32, ofToCode(offset + 3)) + 3;
        const extra: u32 = @as(u32, LL_EXTRA_BITS[ll_c]) + @as(u32, ML_EXTRA_BITS[ml_c]) + of_bits;
        return @as(u32, _.base_seq_overhead) + extra * 8;
    }
}

fn log2Approx(v: u32): u32 {
    if (v <= 1) { return 0; }
    return @as(u32, 31 - @clz(v));
}

/// Configuration for the dynamic-programming optimal LZ77 parser.
pub struct OptimalConfig {
    window_chunk: usize,
    chain_depth: usize,
    min_match: usize,
    max_match: usize,
    hash_log: u5,

    pub static fn default(): OptimalConfig {
        return OptimalConfig {
            window_chunk: 4096,
            chain_depth: 32,
            min_match: 3,
            max_match: 128,
            hash_log: 14,
        };
    }

    pub static fn fast(): OptimalConfig {
        return OptimalConfig {
            window_chunk: 2048,
            chain_depth: 12,
            min_match: 4,
            max_match: 64,
            hash_log: 13,
        };
    }
}

/// Dynamic programming table entry for optimal parsing.
pub struct DpState {
    price: u32,
    offset: u32,
    mlen: u32,
    litlen: u32,
}

/// Candidate match pair returned during DP exploration.
pub struct OptMatch {
    offset: u32,
    length: u32,
}

/// Optimal dynamic-programming LZ77 parser that minimizes estimated RFC 8878 bit cost.
pub struct OptimalParser {
    config: OptimalConfig,
    price_model: PriceModel,
    head: []u32,
    prev: []u32,
    window_mask: usize,

    pub static fn init(alloc: std.mem.Allocator, config: OptimalConfig): !OptimalParser {
        const hsz: usize = @as(usize, 1) << config.hash_log;
        let head = try unsafe { alloc.alloc(u32, hsz) };
        errdefer { unsafe { alloc.free(head); } }
        @memset(head, 0xffff_ffff);

        let prev = try unsafe { alloc.alloc(u32, MAX_BLOCK_SIZE) };
        @memset(prev, 0xffff_ffff);

        return OptimalParser {
            config: config,
            price_model: PriceModel.uniform(),
            head: head,
            prev: prev,
            window_mask: MAX_BLOCK_SIZE - 1,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.head.len > 0) { unsafe { alloc.free(_.head); } _.head = &.{}; }
        if (_.prev.len > 0) { unsafe { alloc.free(_.prev); } _.prev = &.{}; }
    }

    pub fn reset(*_) {
        @memset(_.head, 0xffff_ffff);
        @memset(_.prev, 0xffff_ffff);
    }

    fn hash3(data: []const u8, pos: usize, shift: u5): usize {
        const v: u32 = (@as(u32, data[pos]) |
            (@as(u32, data[pos + 1]) << 8) |
            (@as(u32, data[pos + 2]) << 16)) *% 506832829;
        return @intCast(v >> shift);
    }

    fn insertAndCollect(
        *_,
        data: []const u8,
        pos: usize,
        hshift: u5,
        out_matches: *[16]OptMatch,
    ): usize {
        if (pos + 3 > data.len) { return 0; }
        const h = _.hash3(data, pos, hshift);
        let cur = _.head[h];
        _.prev[pos & _.window_mask] = cur;
        _.head[h] = @intCast(pos);

        let count: usize = 0;
        let best_len: usize = _.config.min_match - 1;
        let steps: usize = 0;

        while (cur != 0xffff_ffff and steps < _.config.chain_depth and count < 16) {
            const cand: usize = @as(usize, cur);
            if (cand >= pos) { break; }
            const dist = pos - cand;
            if (dist > MAX_BLOCK_SIZE) { break; }

            if (data[cand] == data[pos] and data[cand + 1] == data[pos + 1] and data[cand + 2] == data[pos + 2]) {
                let mlen: usize = 3;
                const max_possible = if (data.len - pos < _.config.max_match) data.len - pos else _.config.max_match;
                while (mlen < max_possible and data[cand + mlen] == data[pos + mlen]) {
                    mlen += 1;
                }
                if (mlen > best_len) {
                    best_len = mlen;
                    out_matches[count] = OptMatch {
                        offset: @intCast(dist),
                        length: @intCast(mlen),
                    };
                    count += 1;
                    if (mlen >= _.config.max_match) { break; }
                }
            }
            cur = _.prev[cand & _.window_mask];
            steps += 1;
        }
        return count;
    }

    /// Run optimal DP parsing over `block`, returning literals and RFC 8878 encoded sequences.
    pub fn parseBlock(
        *_,
        alloc: std.mem.Allocator,
        block: []const u8,
        repeat_offsets: *[3]u32,
    ): !BlockMatchResult {
        _.reset();
        _.price_model = PriceModel.fromSample(block);

        let res = BlockMatchResult.empty();
        errdefer res.deinit(alloc);

        if (block.len < 8) {
            try res.literals.appendSlice(alloc, block);
            return res;
        }

        const n = block.len;
        let dp = try unsafe { alloc.alloc(DpState, n + 1) };
        defer { unsafe { alloc.free(dp); } }

        let i: usize = 0;
        while (i <= n) {
            dp[i] = DpState {
                price: 0xffff_ffff,
                offset: 0,
                mlen: 0,
                litlen: 0,
            };
            i += 1;
        }
        dp[0].price = 0;

        const hshift: u5 = @intCast(32 - @as(u6, _.config.hash_log));
        let match_buf: [16]OptMatch = undefined;

        let pos: usize = 0;
        while (pos < n) {
            const cur_price = dp[pos].price;
            if (cur_price == 0xffff_ffff) {
                pos += 1;
                continue;
            }

            // Option A: emit 1 literal byte
            const lit_p = cur_price +| _.price_model.literalCost(block[pos]);
            if (lit_p < dp[pos + 1].price) {
                dp[pos + 1] = DpState {
                    price: lit_p,
                    offset: 0,
                    mlen: 0,
                    litlen: dp[pos].litlen + 1,
                };
            }

            // Option B: evaluate matches found in hash chain
            const mcount = _.insertAndCollect(block, pos, hshift, &match_buf);
            let mi: usize = 0;
            while (mi < mcount) {
                const m = match_buf[mi];
                const is_rep = (m.offset == repeat_offsets[0] or m.offset == repeat_offsets[1] or m.offset == repeat_offsets[2]);
                const end_p = pos + @as(usize, m.length);
                if (end_p <= n) {
                    const seq_p = cur_price +| _.price_model.sequenceCost(dp[pos].litlen, m.length, m.offset, is_rep);
                    if (seq_p < dp[end_p].price) {
                        dp[end_p] = DpState {
                            price: seq_p,
                            offset: m.offset,
                            mlen: m.length,
                            litlen: 0,
                        };
                    }
                }
                mi += 1;
            }
            pos += 1;
        }

        // Backtrack optimal path from dp[n] -> dp[0]
        let rev_matches = ManagedVec<OptMatch>.init(alloc);
        let rev_positions = ManagedVec<usize>.init(alloc);

        let cur_pos: usize = n;
        while (cur_pos > 0) {
            const st = dp[cur_pos];
            if (st.mlen > 0) {
                const start_pos = cur_pos - @as(usize, st.mlen);
                try rev_matches.push(OptMatch { offset: st.offset, length: st.mlen });
                try rev_positions.push(start_pos);
                cur_pos = start_pos;
            } else {
                cur_pos -= 1;
            }
        }

        // Forward emission of literals and sequences
        let anchor: usize = 0;
        let idx = rev_matches.items.len;
        while (idx > 0) {
            idx -= 1;
            const m = rev_matches.items[idx];
            const m_pos = rev_positions.items[idx];
            const ll_len = m_pos - anchor;
            if (ll_len > 0) {
                try res.literals.appendSlice(alloc, block[anchor..m_pos]);
            }
            const enc_of = encodeOptRepOff(m.offset, @intCast(ll_len), repeat_offsets);
            try res.sequences.append(alloc, Sequence {
                ll: @intCast(ll_len),
                ml: m.length,
                of: enc_of,
            });
            anchor = m_pos + @as(usize, m.length);
        }

        if (anchor < n) {
            try res.literals.appendSlice(alloc, block[anchor..n]);
        }
        return res;
    }
}

fn encodeOptRepOff(actual_off: u32, ll: u32, reps: *[3]u32): u32 {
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
