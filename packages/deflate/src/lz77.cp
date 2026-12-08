// LZ77 string matching (greedy, lazy, fast) and PNG/image RLE compression.
// Ported 1:1 from crates.io/deflate@1.0.0 src/matching.rs, src/lz77.rs, and src/rle.rs.

import { MIN_MATCH, MAX_MATCH, MAX_DISTANCE } from "./huffman_table.cp";
import { ChainedHashTable, WINDOW_SIZE, HASH_BYTES } from "./chained_hash_table.cp";
import { DynamicWriter, BufferStatus } from "./lzvalue.cp";
import { CompressionOptions, SpecialOptions, MatchingType } from "./compression_options.cp";

const std = @import("std");

/// Result of a longest-match search.
pub struct MatchResult {
    pub length: usize,
    pub distance: usize,

    pub static fn none(): MatchResult {
        return MatchResult { length: 0, distance: 0 };
    }
}

/// Compute the number of matching bytes at `data[current_pos..]` vs `data[pos_to_check..]`, capped at `MAX_MATCH` (258).
pub fn getMatchLength(data: []const u8, current_pos: usize, pos_to_check: usize): usize {
    if (pos_to_check >= current_pos or current_pos >= data.len) return 0;
    const max_len = @min(@as(usize, MAX_MATCH), data.len - current_pos);
    let len: usize = 0;
    while (len < max_len and data[current_pos + len] == data[pos_to_check + len]) {
        len += 1;
    }
    return len;
}

/// Find the longest match in the hash chain starting from `start_pos` for `data[position..]`.
/// Ported from `deflate::matching::longest_match`.
pub fn longestMatch(
    data: []const u8,
    hash_table: *const ChainedHashTable,
    position: usize,
    prev_len: usize,
    max_hash_checks: u16,
    prev_head: u16,
): MatchResult {
    if (position + @as(usize, MIN_MATCH) > data.len or max_hash_checks == 0) {
        return MatchResult.none();
    }

    const limit: usize = if (position > @as(usize, MAX_DISTANCE)) (position - @as(usize, MAX_DISTANCE)) else 0;
    let best_len: usize = @max(prev_len, @as(usize, MIN_MATCH) - 1);
    let best_dist: usize = 0;
    const max_possible: usize = @min(@as(usize, MAX_MATCH), data.len - position);

    let cur_pos: usize = @as(usize, prev_head);
    let checks: u16 = 0;
    while (checks < max_hash_checks) {
        if (cur_pos >= position or cur_pos < limit) break;
        const dist = position - cur_pos;
        if (dist == 0 or dist > @as(usize, MAX_DISTANCE)) break;

        // Fast rejection on the byte at best_len and first byte
        if (best_len < max_possible and data[cur_pos + best_len] == data[position + best_len] and data[cur_pos] == data[position]) {
            const mlen = getMatchLength(data, position, cur_pos);
            if (mlen > best_len) {
                best_len = mlen;
                best_dist = dist;
                if (best_len >= max_possible) break;
            }
        }

        const next_pos: usize = @as(usize, hash_table.getPrev(cur_pos));
        if (next_pos >= cur_pos or next_pos == 0 and cur_pos == 0) break;
        cur_pos = next_pos;
        checks += 1;
    }

    if (best_dist > 0 and best_len >= @as(usize, MIN_MATCH)) {
        return MatchResult { length: best_len, distance: best_dist };
    }
    return MatchResult.none();
}

/// Fast single-check match finder (`deflate::matching::longest_match_fast`).
pub fn longestMatchFast(
    data: []const u8,
    position: usize,
    prev_head: u16,
): MatchResult {
    const cur_pos: usize = @as(usize, prev_head);
    if (cur_pos >= position or position + @as(usize, MIN_MATCH) > data.len) return MatchResult.none();
    const dist = position - cur_pos;
    if (dist == 0 or dist > @as(usize, MAX_DISTANCE)) return MatchResult.none();
    const mlen = getMatchLength(data, position, cur_pos);
    if (mlen >= @as(usize, MIN_MATCH)) {
        return MatchResult { length: mlen, distance: dist };
    }
    return MatchResult.none();
}

/// Status returned by an LZ77 block compression step (`deflate::lz77::ProcessStatus`).
pub enum ProcessStatus {
    Ok,
    BufferFull,
}

/// Summary returned by `lz77CompressBlock` or `processChunkGreedyRle`.
pub struct LZ77Result {
    pub bytes_processed: usize,
    pub status: ProcessStatus,
}

/// RLE-only compressor emitting only literals and distance-1 matches (`deflate::rle::process_chunk_greedy_rle`).
/// Ideal for PNG scanlines and sparse/repetitive binary streams.
pub fn processChunkGreedyRle(
    data: []const u8,
    start_pos: usize,
    end_pos: usize,
    writer: *DynamicWriter,
): !LZ77Result {
    if (start_pos >= end_pos or start_pos >= data.len) {
        return LZ77Result { bytes_processed: 0, status: ProcessStatus.Ok };
    }
    const end = @min(end_pos, data.len);
    let pos = start_pos;
    let prev_byte: u8 = if (pos > 0) data[pos - 1] else 0;
    let have_prev: bool = pos > 0;

    while (pos < end) {
        const cur = data[pos];
        if (have_prev and cur == prev_byte) {
            let run: usize = 1;
            const max_run = @min(@as(usize, MAX_MATCH), end - pos);
            while (run < max_run and data[pos + run] == cur) {
                run += 1;
            }
            if (run >= @as(usize, MIN_MATCH)) {
                const st = try writer.writeLengthRle(@intCast(run));
                pos += run;
                if (st == BufferStatus.Full) {
                    return LZ77Result { bytes_processed: pos - start_pos, status: ProcessStatus.BufferFull };
                }
                continue;
            }
        }
        const st = try writer.writeLiteral(cur);
        prev_byte = cur;
        have_prev = true;
        pos += 1;
        if (st == BufferStatus.Full) {
            return LZ77Result { bytes_processed: pos - start_pos, status: ProcessStatus.BufferFull };
        }
    }
    return LZ77Result { bytes_processed: pos - start_pos, status: ProcessStatus.Ok };
}

/// Compress a slice `data[start_pos .. end_pos]` into `DynamicWriter` using LZ77 (Greedy, Lazy, RLE, or HuffmanOnly).
/// Ported from `deflate::lz77::lz77_compress_block`.
pub fn lz77CompressBlock(
    data: []const u8,
    start_pos: usize,
    end_pos: usize,
    hash_table: *ChainedHashTable,
    writer: *DynamicWriter,
    options: CompressionOptions,
): !LZ77Result {
    if (start_pos >= end_pos or start_pos >= data.len) {
        return LZ77Result { bytes_processed: 0, status: ProcessStatus.Ok };
    }
    const end = @min(end_pos, data.len);

    // Special mode: RLE
    if (options.isRle()) {
        return try processChunkGreedyRle(data, start_pos, end, writer);
    }

    // Special mode: HuffmanOnly (literals only)
    if (options.isHuffmanOnly()) {
        let pos = start_pos;
        while (pos < end) {
            const st = try writer.writeLiteral(data[pos]);
            pos += 1;
            if (st == BufferStatus.Full) {
                return LZ77Result { bytes_processed: pos - start_pos, status: ProcessStatus.BufferFull };
            }
        }
        return LZ77Result { bytes_processed: pos - start_pos, status: ProcessStatus.Ok };
    }

    const use_lazy = options.usesLazyMatching();
    let pos = start_pos;
    let pending_match = MatchResult.none();
    let has_pending = false;

    while (pos < end) {
        const remaining = end - pos;
        if (remaining < @as(usize, MIN_MATCH)) {
            if (has_pending) {
                const st = try writer.writeLengthDistance(@intCast(pending_match.length), @intCast(pending_match.distance));
                let adv: usize = 1;
                while (adv < pending_match.length and pos + adv < end) {
                    * = hash_table.insertAt(data, pos + adv);
                    adv += 1;
                }
                pos += pending_match.length;
                has_pending = false;
                if (st == BufferStatus.Full) {
                    return LZ77Result { bytes_processed: pos - start_pos, status: ProcessStatus.BufferFull };
                }
                continue;
            }
            const st = try writer.writeLiteral(data[pos]);
            pos += 1;
            if (st == BufferStatus.Full) {
                return LZ77Result { bytes_processed: pos - start_pos, status: ProcessStatus.BufferFull };
            }
            continue;
        }

        const prev_head = hash_table.insertAt(data, pos);
        const cur_match = if (options.max_hash_checks == 1)
            longestMatchFast(data[0..end], pos, prev_head)
        else
            longestMatch(data[0..end], hash_table, pos, if (has_pending) pending_match.length else 0, options.max_hash_checks, prev_head);

        if (use_lazy) {
            if (has_pending) {
                if (cur_match.length > pending_match.length) {
                    // Emit literal at pos - 1 and keep new longer match as pending
                    const st = try writer.writeLiteral(data[pos - 1]);
                    pending_match = cur_match;
                    if (pending_match.length >= @as(usize, options.lazy_if_less_than)) {
                        const st2 = try writer.writeLengthDistance(@intCast(pending_match.length), @intCast(pending_match.distance));
                        let adv: usize = 1;
                        while (adv < pending_match.length and pos + adv < end) {
                            * = hash_table.insertAt(data, pos + adv);
                            adv += 1;
                        }
                        pos += pending_match.length;
                        has_pending = false;
                        if (st == BufferStatus.Full or st2 == BufferStatus.Full) {
                            return LZ77Result { bytes_processed: pos - start_pos, status: ProcessStatus.BufferFull };
                        }
                        continue;
                    }
                    pos += 1;
                    if (st == BufferStatus.Full) {
                        return LZ77Result { bytes_processed: pos - start_pos, status: ProcessStatus.BufferFull };
                    }
                    continue;
                } else {
                    // Emit the pending match starting at pos - 1
                    const mlen = pending_match.length;
                    const mdist = pending_match.distance;
                    const st = try writer.writeLengthDistance(@intCast(mlen), @intCast(mdist));
                    let adv: usize = 1;
                    while (adv < mlen - 1 and pos + adv < end) {
                        * = hash_table.insertAt(data, pos + adv);
                        adv += 1;
                    }
                    pos = (pos - 1) + mlen;
                    has_pending = false;
                    if (st == BufferStatus.Full) {
                        return LZ77Result { bytes_processed: pos - start_pos, status: ProcessStatus.BufferFull };
                    }
                    continue;
                }
            } else if (cur_match.length >= @as(usize, MIN_MATCH)) {
                if (cur_match.length < @as(usize, options.lazy_if_less_than) and pos + 1 < end) {
                    pending_match = cur_match;
                    has_pending = true;
                    pos += 1;
                    continue;
                } else {
                    const st = try writer.writeLengthDistance(@intCast(cur_match.length), @intCast(cur_match.distance));
                    let adv: usize = 1;
                    while (adv < cur_match.length and pos + adv < end) {
                        * = hash_table.insertAt(data, pos + adv);
                        adv += 1;
                    }
                    pos += cur_match.length;
                    if (st == BufferStatus.Full) {
                        return LZ77Result { bytes_processed: pos - start_pos, status: ProcessStatus.BufferFull };
                    }
                    continue;
                }
            } else {
                const st = try writer.writeLiteral(data[pos]);
                pos += 1;
                if (st == BufferStatus.Full) {
                    return LZ77Result { bytes_processed: pos - start_pos, status: ProcessStatus.BufferFull };
                }
                continue;
            }
        } else {
            // Greedy matching
            if (cur_match.length >= @as(usize, MIN_MATCH)) {
                const st = try writer.writeLengthDistance(@intCast(cur_match.length), @intCast(cur_match.distance));
                let adv: usize = 1;
                while (adv < cur_match.length and pos + adv < end) {
                    * = hash_table.insertAt(data, pos + adv);
                    adv += 1;
                }
                pos += cur_match.length;
                if (st == BufferStatus.Full) {
                    return LZ77Result { bytes_processed: pos - start_pos, status: ProcessStatus.BufferFull };
                }
            } else {
                const st = try writer.writeLiteral(data[pos]);
                pos += 1;
                if (st == BufferStatus.Full) {
                    return LZ77Result { bytes_processed: pos - start_pos, status: ProcessStatus.BufferFull };
                }
            }
        }
    }

    if (has_pending) {
        * = try writer.writeLengthDistance(@intCast(pending_match.length), @intCast(pending_match.distance));
        pos = (pos - 1) + pending_match.length;
    }

    return LZ77Result { bytes_processed: pos - start_pos, status: ProcessStatus.Ok };
}
