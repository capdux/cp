// Dictionary-aware Zstandard compressor (raw and formatted RFC 8878 dictionaries).
// Mirrors crates.io/ruzstd/src/encoding/frame_compressor.rs dictionary support.

const std = @import("std");
import {
    MAX_BLOCK_SIZE,
    BlockType,
    BlockHeader,
    Sequence,
} from "./blocks.cp";
import { ZstdDictionary } from "./dictionary.cp";
import { BlockMatchResult, writeFrameHeader } from "./encoder.cp";
import { compressLiteralsSection } from "./huff0_tree.cp";
import { encodeSequencesAdaptive } from "./custom_fse_enc.cp";

/// Dictionary-prefixed LZ77 compressor that finds matches spanning into dictionary history
/// and writes valid RFC 8878 frames with optional `Dictionary_ID`.
pub struct DictCompressor {
    dict: ZstdDictionary,
    write_checksum: bool,

    pub static fn init(alloc: std.mem.Allocator, raw_dict: []const u8): !DictCompressor {
        const parsed = try ZstdDictionary.parse(alloc, raw_dict);
        return DictCompressor {
            dict: parsed,
            write_checksum: true,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.dict.deinit(alloc);
    }

    pub fn dictId(): u32 {
        return _.dict.dictId();
    }

    pub fn dictContentLen(): usize {
        return _.dict.contentSlice().len;
    }

    /// Compress `input` referencing `_.dict` content as prefix history.
    /// Decompressible with `decompressWithDict(alloc, compressed, raw_dict)`.
    pub fn compress(alloc: std.mem.Allocator, input: []const u8): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);

        const dict_bytes = _.dict.contentSlice();
        const did_opt: u32? = if (_.dict.is_formatted and _.dict.id != 0) _.dict.id else null;
        const win_raw: u64 = @as(u64, input.len + dict_bytes.len);
        const win_sz: u64 = if (win_raw < 1024) 1024 else if (win_raw > MAX_BLOCK_SIZE * 2) MAX_BLOCK_SIZE * 2 else win_raw;

        try writeFrameHeader(alloc, &out, @as(u64, input.len), win_sz, did_opt, _.write_checksum);

        let repeat_offsets: [3]u32 = if (_.dict.is_formatted) _.dict.repeat_offsets else [1, 4, 8];

        if (input.len == 0) {
            const bh = BlockHeader { last_block: true, block_type: BlockType.raw, content_size: 0 };
            const hb = bh.encode();
            try out.appendSlice(alloc, &hb);
        } else {
            // Build combined [dict_content || input] window for dictionary-prefixed matching
            let pos: usize = 0;
            while (pos < input.len) {
                const rem = input.len - pos;
                const chunk_len = if (rem > MAX_BLOCK_SIZE) MAX_BLOCK_SIZE else rem;
                const chunk = input[pos..pos + chunk_len];
                const is_last = (pos + chunk_len >= input.len);

                let saved_reps = repeat_offsets;
                let matches = try findMatchesWithPrefix(alloc, dict_bytes, chunk, &repeat_offsets);
                defer matches.deinit(alloc);

                let comp_buf = std.ArrayListUnmanaged(u8).empty;
                defer comp_buf.deinit(alloc);

                * = try compressLiteralsSection(alloc, matches.literals.items, &comp_buf);
                * = try encodeSequencesAdaptive(alloc, matches.sequences.items, &comp_buf);

                if (comp_buf.items.len < chunk.len) {
                    const bh = BlockHeader {
                        last_block: is_last,
                        block_type: BlockType.compressed,
                        content_size: @intCast(comp_buf.items.len),
                    };
                    const hb = bh.encode();
                    try out.appendSlice(alloc, &hb);
                    try out.appendSlice(alloc, comp_buf.items);
                } else {
                    repeat_offsets = saved_reps;
                    const bh = BlockHeader {
                        last_block: is_last,
                        block_type: BlockType.raw,
                        content_size: @intCast(chunk.len),
                    };
                    const hb = bh.encode();
                    try out.appendSlice(alloc, &hb);
                    try out.appendSlice(alloc, chunk);
                }
                pos += chunk_len;
            }
        }

        if (_.write_checksum) {
            const csum32: u32 = @truncate(std.hash.XxHash64.hash(0, input));
            try out.append(alloc, @intCast(csum32 & 0xff));
            try out.append(alloc, @intCast((csum32 >> 8) & 0xff));
            try out.append(alloc, @intCast((csum32 >> 16) & 0xff));
            try out.append(alloc, @intCast((csum32 >> 24) & 0xff));
        }
        return try out.toOwnedSlice(alloc);
    }
}

fn hash4Prefix(buf: []const u8, pos: usize, shift: u5): usize {
    const v: u32 = @as(u32, buf[pos]) |
        (@as(u32, buf[pos + 1]) << 8) |
        (@as(u32, buf[pos + 2]) << 16) |
        (@as(u32, buf[pos + 3]) << 24);
    return @intCast((v *% 2654435761) >> shift);
}

/// LZ77 match finder over `combined = [prefix || block]`, returning sequences solely for `block`
/// with offsets allowed to reach back into `prefix` (dictionary content).
fn findMatchesWithPrefix(
    alloc: std.mem.Allocator,
    prefix: []const u8,
    block: []const u8,
    repeat_offsets: *[3]u32,
): !BlockMatchResult {
    let res = BlockMatchResult.empty();
    errdefer res.deinit(alloc);

    if (block.len < 8) {
        try res.literals.appendSlice(alloc, block);
        return res;
    }

    // Cap prefix to last 64 KiB so offsets stay small and fast
    const pfx_slice = if (prefix.len > 65536) prefix[prefix.len - 65536..] else prefix;
    const total_len = pfx_slice.len + block.len;
    let combined = try unsafe { alloc.alloc(u8, total_len) };
    defer { unsafe { alloc.free(combined); } }
    if (pfx_slice.len > 0) {
        @memcpy(combined[0..pfx_slice.len], pfx_slice);
    }
    @memcpy(combined[pfx_slice.len..total_len], block);

    const hlog: u5 = 14;
    const hshift: u5 = 18;
    const hlen: usize = @as(usize, 1) << hlog;
    let ht = try unsafe { alloc.alloc(u32, hlen) };
    defer { unsafe { alloc.free(ht); } }
    @memset(ht, 0xffff_ffff);

    // Pre-populate hash table with dictionary prefix positions
    if (pfx_slice.len >= 4) {
        let p: usize = 0;
        while (p + 4 <= pfx_slice.len) {
            const h = hash4Prefix(combined, p, hshift);
            ht[h] = @intCast(p);
            p += 1;
        }
    }

    let anchor: usize = pfx_slice.len;
    let pos: usize = pfx_slice.len;
    const limit: usize = total_len - 4;

    while (pos < limit) {
        const h = hash4Prefix(combined, pos, hshift);
        const prev = ht[h];
        ht[h] = @intCast(pos);

        if (prev != 0xffff_ffff) {
            const cand: usize = @as(usize, prev);
            const dist = pos - cand;
            if (dist > 0 and dist <= MAX_BLOCK_SIZE and
                combined[cand] == combined[pos] and
                combined[cand + 1] == combined[pos + 1] and
                combined[cand + 2] == combined[pos + 2] and
                combined[cand + 3] == combined[pos + 3])
            {
                let mlen: usize = 4;
                while (pos + mlen < total_len and combined[cand + mlen] == combined[pos + mlen] and mlen < 65536) {
                    mlen += 1;
                }
                const ll_len = pos - anchor;
                if (ll_len > 0) {
                    try res.literals.appendSlice(alloc, combined[anchor..pos]);
                }
                const enc_of = encodeDictRepOff(@intCast(dist), @intCast(ll_len), repeat_offsets);
                try res.sequences.append(alloc, Sequence {
                    ll: @intCast(ll_len),
                    ml: @intCast(mlen),
                    of: enc_of,
                });
                pos += mlen;
                anchor = pos;
                continue;
            }
        }
        pos += 1;
    }

    if (anchor < total_len) {
        try res.literals.appendSlice(alloc, combined[anchor..total_len]);
    }
    return res;
}

fn encodeDictRepOff(actual_off: u32, ll: u32, reps: *[3]u32): u32 {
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

/// Convenience function: compress `input` with a raw or formatted dictionary.
pub fn compressWithDict(alloc: std.mem.Allocator, input: []const u8, raw_dict: []const u8): ![]u8 {
    let dc = try DictCompressor.init(alloc, raw_dict);
    defer dc.deinit(alloc);
    return try dc.compress(alloc, input);
}
