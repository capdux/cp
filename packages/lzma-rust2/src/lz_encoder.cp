// lzma-rust2/src/lz_encoder.cp
// LZ sliding-window encoder, CRC-based 2/3/4-byte hash tables (Hash234),
// Hash Chain (HC4), and Binary Tree (BT4) match finders matching
// crates.io/lzma-rust2@0.26.0 (src/lz/{mod,hash234,hc4,bt4,lz_encoder}.rs).

const std = @import("std");
const builtin = @import("builtin");

import { LzmaErrorSet } from "./error.cp";
import { CRC32_TABLE } from "./crc.cp";
import { DICT_SIZE_MIN, MATCH_LEN_MIN, MATCH_LEN_MAX } from "./state.cp";

// ============================================================================
// Constants & Alignment Parameters
// ============================================================================

/// Number of entries in the 2-byte hash table (1024).
pub const HASH2_SIZE: u32 = 1 << 10;

/// Bitmask for indexing the 2-byte hash table.
pub const HASH2_MASK: u32 = HASH2_SIZE - 1;

/// Number of entries in the 3-byte hash table (65536).
pub const HASH3_SIZE: u32 = 1 << 16;

/// Bitmask for indexing the 3-byte hash table.
pub const HASH3_MASK: u32 = HASH3_SIZE - 1;

/// Minimum size of the 4-byte hash table (65536).
pub const HASH4_MIN_SIZE: u32 = 1 << 16;

/// Maximum size of the 4-byte hash table (16M + 1 -> 16M).
pub const HASH4_MAX_MASK: u32 = 1 << 24;

/// Cache-line alignment for sliding window compaction (64 bytes).
pub const MOVE_BLOCK_ALIGN: i32 = 64;

/// Bitmask that rounds a window offset down to a 64-byte boundary.
pub const MOVE_BLOCK_ALIGN_MASK: i32 = ~@as(i32, MOVE_BLOCK_ALIGN - 1);

/// Maximum signed position before match-finder table normalization is triggered.
pub const MAX_LZ_POS: i32 = 0x7FFFFFFF;

/// Minimum lookahead required for HC4 match finding.
pub const HC4_REQUIRED_FLUSHING: i32 = 4;

/// Minimum lookahead required for HC4 when finishing.
pub const HC4_REQUIRED_FINISHING: i32 = 4;

/// Minimum lookahead required for BT4 when finishing.
pub const BT4_REQUIRED_FINISHING: i32 = 4;

/// Native machine word size used by word-at-a-time match extension.
const EXTEND_WORD_SIZE: usize = @sizeOf(usize);

/// Golden ratio multiplier (TEA constant) for auxiliary single-byte hashing.
const GOLDEN_HASH_MULT: u32 = 0x9E3779B9;

/// Maximum dictionary size supported by HC4 (signed 32-bit positions).
pub const HC4_MAX_DICT_SIZE: u32 = 0x7FFFFFFF;

/// Maximum dictionary size supported by BT4 (two signed tree slots per dict entry).
pub const BT4_MAX_DICT_SIZE: u32 = (0x7FFFFFFF - 1) / 2;

/// Upper cap on sliding window reserve space (512 MiB).
const WINDOW_RESERVE_MAX: u32 = 512 << 20;

/// Minimum sliding window reserve space addition (256 KiB).
const WINDOW_RESERVE_MIN_ADD: u32 = 256 << 10;

// ============================================================================
// Low-Level Match Extension & Position Normalization Utilities
// ============================================================================

/// Multiplies a non-negative `i32` index by 2 using unsigned left shift
/// to match upstream `bt4::sh_left`.
fn shLeftI32(value: i32): i32 {
    const u: u32 = @bitCast(value);
    return @bitCast(u << 1);
}

/// Extends a match between two byte slices using native word-at-a-time comparisons
/// followed by a scalar byte tail.
pub fn extendMatchSafe(s1: []const u8, s2: []const u8): usize {
    const len: usize = if (s1.len < s2.len) s1.len else s2.len;
    let matched: usize = 0;

    while (matched + EXTEND_WORD_SIZE <= len) {
        let word1: usize = 0;
        let word2: usize = 0;
        const b1 = s1[matched .. matched + EXTEND_WORD_SIZE];
        const b2 = s2[matched .. matched + EXTEND_WORD_SIZE];

        if (builtin.cpu.arch.endian() == .little) {
            word1 = std.mem.readInt(usize, b1[0..EXTEND_WORD_SIZE], .little);
            word2 = std.mem.readInt(usize, b2[0..EXTEND_WORD_SIZE], .little);
        } else {
            word1 = std.mem.readInt(usize, b1[0..EXTEND_WORD_SIZE], .big);
            word2 = std.mem.readInt(usize, b2[0..EXTEND_WORD_SIZE], .big);
        }

        if (word1 == word2) {
            matched += EXTEND_WORD_SIZE;
        } else {
            const diff_bits: usize = word1 ^ word2;
            const matching_bytes: usize = if (builtin.cpu.arch.endian() == .little)
                (@as(usize, @ctz(diff_bits)) / 8)
            else
                (@as(usize, @clz(diff_bits)) / 8);
            return matched + matching_bytes;
        }
    }

    while (matched < len and s1[matched] == s2[matched]) {
        matched += 1;
    }

    return matched;
}

/// Extends a match starting at `read_pos + current_len` against `read_pos + current_len - distance`
/// up to `limit` total match bytes.
pub fn extendMatch(
    buf: []const u8,
    read_pos: i32,
    current_len: i32,
    distance: i32,
    limit: i32,
): i32 {
    if (current_len >= limit) {
        return current_len;
    }
    const start1: usize = @intCast(read_pos + current_len);
    const dist_u: usize = @intCast(distance);
    if (dist_u > start1 or start1 >= buf.len) {
        return current_len;
    }
    const start2: usize = start1 - dist_u;
    const logical_ext: usize = @intCast(limit - current_len);
    const physical_ext: usize = buf.len - start1;
    const ext_limit: usize = if (logical_ext < physical_ext) logical_ext else physical_ext;
    if (ext_limit == 0) {
        return current_len;
    }

    const s1 = buf[start1 .. start1 + ext_limit];
    const s2 = buf[start2 .. start2 + ext_limit];
    const extension: i32 = @intCast(extendMatchSafe(s1, s2));
    return current_len + extension;
}

/// Computes the total sliding-window buffer size in bytes for the given dictionary
/// and lookbehind/lookahead requirements.
pub fn getBufSize(
    dict_size: u32,
    extra_size_before: u32,
    extra_size_after: u32,
    match_len_max: u32,
): u32 {
    const keep_size_before: u64 = @as(u64, extra_size_before) + @as(u64, dict_size);
    const keep_size_after: u64 = @as(u64, extra_size_after) + @as(u64, match_len_max);
    const raw_reserve: u64 = @as(u64, dict_size / 2) + @as(u64, WINDOW_RESERVE_MIN_ADD);
    const reserve_size: u64 = if (raw_reserve < @as(u64, WINDOW_RESERVE_MAX))
        raw_reserve
    else
        @as(u64, WINDOW_RESERVE_MAX);
    const total: u64 = keep_size_before + keep_size_after + reserve_size;
    if (total > 0xFFFFFFFF) {
        return 0xFFFFFFFF;
    }
    return @intCast(total);
}

/// Normalizes an array of match-finder positions by subtracting `norm_offset`,
/// clamping any position `<= norm_offset` to `0` (the "no position" sentinel).
pub fn normalizePositions(positions: []i32, norm_offset: i32) {
    let i: usize = 0;
    while (i < positions.len) {
        const p = positions[i];
        if (p <= norm_offset) {
            positions[i] = 0;
        } else {
            positions[i] = p - norm_offset;
        }
        i += 1;
    }
}

/// Computes `ceil(numerator / denominator)` for `u32` values without overflow.
fn divCeilU32(numerator: u32, denominator: u32): u32 {
    if (numerator == 0) return 0;
    return ((numerator - 1) / denominator) + 1;
}

// ============================================================================
// MatchFinderMode
// ============================================================================

/// Match finder algorithm used by `LzEncoder` (`lzma_rust2::MfType`).
pub enum MatchFinderMode: u8 {
    /// Hash Chain with 4-byte hashing (faster, lower compression ratio).
    Hc4 = 0,
    /// Binary Tree with 4-byte hashing (slower, higher compression ratio).
    Bt4 = 1,

    /// Returns the estimated match-finder memory usage in KiB for `dict_size`.
    pub fn getMemoryUsage(dict_size: u32): u32 {
        return switch (_) {
            MatchFinderMode.Hc4 => Hc4MatchFinder.getMemUsage(dict_size),
            MatchFinderMode.Bt4 => Bt4MatchFinder.getMemUsage(dict_size),
        };
    }

    /// Returns the maximum valid dictionary size for this match finder.
    pub fn maxDictSize(): u32 {
        return switch (_) {
            MatchFinderMode.Hc4 => HC4_MAX_DICT_SIZE,
            MatchFinderMode.Bt4 => BT4_MAX_DICT_SIZE,
        };
    }

    /// Returns the canonical lowercase name of the match finder.
    pub fn name(): []const u8 {
        return switch (_) {
            MatchFinderMode.Hc4 => "hc4",
            MatchFinderMode.Bt4 => "bt4",
        };
    }

    /// Parses a match finder mode from its canonical name.
    pub static fn fromName(s: []const u8): MatchFinderMode? {
        if (std.mem.eql(u8, s, "hc4") or std.mem.eql(u8, s, "HC4")) {
            return MatchFinderMode.Hc4;
        }
        if (std.mem.eql(u8, s, "bt4") or std.mem.eql(u8, s, "BT4")) {
            return MatchFinderMode.Bt4;
        }
        return null;
    }
}

// ============================================================================
// Matches
// ============================================================================

/// Stores candidate `(length, distance)` match pairs discovered at the current
/// encoder position, ordered by strictly increasing match length.
pub struct Matches {
    pub allocator: std.mem.Allocator,
    pub len: []u32,
    pub dist: []i32,
    pub count: u32,
    pub capacity: usize,

    /// Allocates a `Matches` container capable of holding `count_max` candidates.
    pub static fn init(allocator: std.mem.Allocator, count_max: usize): !Matches {
        const cap: usize = if (count_max > 0) count_max else 1;
        const len_buf = try unsafe { allocator.alloc(u32, cap) };
        errdefer { unsafe { allocator.free(len_buf); } }
        const dist_buf = try unsafe { allocator.alloc(i32, cap) };
        errdefer { unsafe { allocator.free(dist_buf); } }

        @memset(len_buf, 0);
        @memset(dist_buf, 0);

        return Matches {
            allocator: allocator,
            len: len_buf,
            dist: dist_buf,
            count: 0,
            capacity: cap,
        };
    }

    /// Releases the underlying length and distance arrays.
    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.len); }
        unsafe { _.allocator.free(_.dist); }
        _.count = 0;
        _.capacity = 0;
    }

    /// Resets the candidate count to zero without deallocating storage.
    pub fn clear(*_) {
        _.count = 0;
    }

    /// Appends a `(match_len, match_dist)` pair if capacity permits.
    pub fn push(*_, match_len: u32, match_dist: i32) {
        const idx: usize = @intCast(_.count);
        if (idx < _.capacity) {
            _.len[idx] = match_len;
            _.dist[idx] = match_dist;
            _.count += 1;
        }
    }

    /// Returns `true` when no matches were found at the current position.
    pub fn isEmpty(): bool {
        return _.count == 0;
    }

    /// Returns the longest match length, or `0` if empty.
    pub fn longestLen(): u32 {
        if (_.count == 0) return 0;
        const idx: usize = @intCast(_.count - 1);
        return _.len[idx];
    }

    /// Returns the distance associated with the longest match, or `0` if empty.
    pub fn longestDist(): i32 {
        if (_.count == 0) return 0;
        const idx: usize = @intCast(_.count - 1);
        return _.dist[idx];
    }

    /// Returns the active slice of match lengths.
    pub fn activeLens(): []const u32 {
        const cnt: usize = @intCast(_.count);
        return _.len[0..cnt];
    }

    /// Returns the active slice of match distances.
    pub fn activeDists(): []const i32 {
        const cnt: usize = @intCast(_.count);
        return _.dist[0..cnt];
    }
}

// ============================================================================
// Hash234 (CRC-based 2-, 3-, and 4-byte Hash Tables)
// ============================================================================

/// Multi-level hash table tracking the most recent sliding-window positions
/// for 2-byte, 3-byte, and 4-byte prefixes (`lzma_rust2::lz::hash234::Hash234`).
pub struct Hash234 {
    pub allocator: std.mem.Allocator,
    pub hash2_table: []i32,
    pub hash3_table: []i32,
    pub hash4_table: []i32,
    pub hash4_size: u32,
    pub hash4_mask: u32,
    pub hash2_value: i32,
    pub hash3_value: i32,
    pub hash4_value: i32,

    /// Computes the power-of-two size of the 4-byte hash table for `dict_size`.
    pub static fn getHash4Size(dict_size: u32): u32 {
        if (dict_size <= 1) {
            return HASH4_MIN_SIZE;
        }
        let h: u32 = dict_size - 1;
        h |= h >> 1;
        h |= h >> 2;
        h |= h >> 4;
        h |= h >> 8;
        h >>= 1;
        h |= 0xFFFF;
        if (h > HASH4_MAX_MASK) {
            h >>= 1;
        }
        return h + 1;
    }

    /// Returns the estimated memory usage in KiB of `Hash234` for `dict_size`.
    pub static fn getMemUsage(dict_size: u32): u32 {
        return (HASH2_SIZE + HASH3_SIZE + Hash234.getHash4Size(dict_size)) / (1024 / 4) + 4;
    }

    /// Allocates and zero-initializes the 2-, 3-, and 4-byte hash tables.
    pub static fn init(allocator: std.mem.Allocator, dict_size: u32): !Hash234 {
        const h4_size: u32 = Hash234.getHash4Size(dict_size);
        const h4_mask: u32 = h4_size - 1;

        const h2 = try unsafe { allocator.alloc(i32, @intCast(HASH2_SIZE)) };
        errdefer { unsafe { allocator.free(h2); } }
        const h3 = try unsafe { allocator.alloc(i32, @intCast(HASH3_SIZE)) };
        errdefer { unsafe { allocator.free(h3); } }
        const h4 = try unsafe { allocator.alloc(i32, @intCast(h4_size)) };
        errdefer { unsafe { allocator.free(h4); } }

        @memset(h2, 0);
        @memset(h3, 0);
        @memset(h4, 0);

        return Hash234 {
            allocator: allocator,
            hash2_table: h2,
            hash3_table: h3,
            hash4_table: h4,
            hash4_size: h4_size,
            hash4_mask: h4_mask,
            hash2_value: 0,
            hash3_value: 0,
            hash4_value: 0,
        };
    }

    /// Releases all three hash tables.
    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.hash2_table); }
        unsafe { _.allocator.free(_.hash3_table); }
        unsafe { _.allocator.free(_.hash4_table); }
    }

    /// Clears all hash table entries and cached hash values to zero.
    pub fn reset(*_) {
        @memset(_.hash2_table, 0);
        @memset(_.hash3_table, 0);
        @memset(_.hash4_table, 0);
        _.hash2_value = 0;
        _.hash3_value = 0;
        _.hash4_value = 0;
    }

    /// Auxiliary golden-ratio single-byte hash (TEA constant).
    pub static fn hashByteGolden(byte: u8): u32 {
        return (@as(u32, byte)) *% GOLDEN_HASH_MULT;
    }

    /// Computes 2-byte, 3-byte, and 4-byte CRC-based hashes for the first 4 bytes of `buf`.
    pub fn calcHashes(*_, buf: []const u8) {
        const tmp2: u32 = CRC32_TABLE[@as(usize, buf[0])] ^ @as(u32, buf[1]);
        _.hash2_value = @intCast(tmp2 & HASH2_MASK);

        const tmp3: u32 = tmp2 ^ (@as(u32, buf[2]) << 8);
        _.hash3_value = @intCast(tmp3 & HASH3_MASK);

        const tmp4: u32 = tmp3 ^ (CRC32_TABLE[@as(usize, buf[3])] << 5);
        _.hash4_value = @intCast(tmp4 & _.hash4_mask);
    }

    /// Returns the stored LZ position for the current 2-byte hash.
    pub fn getHash2Pos(): i32 {
        const idx: usize = @intCast(_.hash2_value);
        return _.hash2_table[idx];
    }

    /// Returns the stored LZ position for the current 3-byte hash.
    pub fn getHash3Pos(): i32 {
        const idx: usize = @intCast(_.hash3_value);
        return _.hash3_table[idx];
    }

    /// Returns the stored LZ position for the current 4-byte hash.
    pub fn getHash4Pos(): i32 {
        const idx: usize = @intCast(_.hash4_value);
        return _.hash4_table[idx];
    }

    /// Records `pos` as the latest occurrence for the current 2-, 3-, and 4-byte hashes.
    pub fn updateTables(*_, pos: i32) {
        const idx2: usize = @intCast(_.hash2_value);
        const idx3: usize = @intCast(_.hash3_value);
        const idx4: usize = @intCast(_.hash4_value);
        _.hash2_table[idx2] = pos;
        _.hash3_table[idx3] = pos;
        _.hash4_table[idx4] = pos;
    }

    /// Subtracts `offset` from all stored hash-table positions, clamping stale entries to 0.
    pub fn normalize(*_, offset: i32) {
        normalizePositions(_.hash2_table, offset);
        normalizePositions(_.hash3_table, offset);
        normalizePositions(_.hash4_table, offset);
    }
}

// ============================================================================
// LzEncoderData (Sliding Window Buffer & Byte Accessors)
// ============================================================================

/// Holds the sliding-window byte buffer and read/write cursors shared between
/// `LzEncoder` and its active match finder (`lzma_rust2::lz::LzEncoderData`).
pub struct LzEncoderData {
    pub allocator: std.mem.Allocator,
    pub keep_size_before: u32,
    pub keep_size_after: u32,
    pub match_len_max: u32,
    pub nice_len: u32,
    pub buf: []u8,
    pub buf_size: usize,
    pub buf_limit_u16: usize,
    pub read_pos: i32,
    pub read_limit: i32,
    pub finishing: bool,
    pub write_pos: i32,
    pub pending_size: u32,

    /// Allocates and initializes a sliding window buffer for the given parameters.
    pub static fn init(
        allocator: std.mem.Allocator,
        dict_size: u32,
        extra_size_before: u32,
        extra_size_after: u32,
        nice_len: u32,
        match_len_max: u32,
    ): !LzEncoderData {
        const bsize_u32: u32 = getBufSize(
            dict_size,
            extra_size_before,
            extra_size_after,
            match_len_max,
        );
        const bsize: usize = @intCast(bsize_u32);
        if (bsize < 2) {
            return LzmaErrorSet.InvalidInput;
        }
        const buffer = try unsafe { allocator.alloc(u8, bsize) };
        @memset(buffer, 0);

        return LzEncoderData {
            allocator: allocator,
            keep_size_before: extra_size_before + dict_size,
            keep_size_after: extra_size_after + match_len_max,
            match_len_max: match_len_max,
            nice_len: nice_len,
            buf: buffer,
            buf_size: bsize,
            buf_limit_u16: bsize - 2,
            read_pos: -1,
            read_limit: -1,
            finishing: false,
            write_pos: 0,
            pending_size: 0,
        };
    }

    /// Frees the sliding-window buffer.
    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.buf); }
        _.buf_size = 0;
    }

    /// Resets window cursors without reallocating the buffer.
    pub fn reset(*_) {
        _.read_pos = -1;
        _.read_limit = -1;
        _.finishing = false;
        _.write_pos = 0;
        _.pending_size = 0;
    }

    /// Returns `true` once the encoder has advanced past its initial `-1` sentinel.
    pub fn isStarted(): bool {
        return _.read_pos != -1;
    }

    /// Returns the slice starting at the current `read_pos`.
    pub fn readBuffer(): []const u8 {
        const start: usize = @intCast(_.read_pos);
        return _.buf[start..];
    }

    /// Compacts the sliding window by moving active history and lookahead bytes to index 0,
    /// aligned to a 64-byte boundary.
    pub fn moveWindow(*_) {
        const keep_before_i32: i32 = @intCast(_.keep_size_before);
        const move_offset: i32 = (_.read_pos + 1 - keep_before_i32) & MOVE_BLOCK_ALIGN_MASK;
        const move_size: i32 = _.write_pos - move_offset;
        if (move_offset <= 0 or move_size < 0) {
            return;
        }

        const off_u: usize = @intCast(move_offset);
        const size_u: usize = @intCast(move_size);
        if (size_u > 0) {
            std.mem.copyForwards(u8, _.buf[0..size_u], _.buf[off_u .. off_u + size_u]);
        }

        _.read_pos -= move_offset;
        _.read_limit -= move_offset;
        _.write_pos -= move_offset;
    }

    /// Returns `true` if the window contains enough unread data to encode another symbol.
    pub fn hasEnoughData(already_read_len: i32): bool {
        return (_.read_pos - already_read_len) < _.read_limit;
    }

    /// Copies `len` uncompressed bytes ending `backward` bytes before `read_pos + 1`
    /// into `out`.
    pub fn copyUncompressed(
        out: *std.ArrayList(u8),
        allocator: std.mem.Allocator,
        backward: i32,
        len: usize,
    ): !void {
        const start: usize = @intCast(_.read_pos + 1 - backward);
        try out.appendSlice(allocator, _.buf[start .. start + len]);
    }

    /// Returns a read-only slice of `len` uncompressed bytes starting at `read_pos + 1 - backward`.
    pub fn copyUncompressedSlice(backward: i32, len: usize): []const u8 {
        const start: usize = @intCast(_.read_pos + 1 - backward);
        return _.buf[start .. start + len];
    }

    /// Returns the number of unread bytes available from `read_pos` to `write_pos`.
    pub fn getAvail(): i32 {
        return _.write_pos - _.read_pos;
    }

    /// Returns the current `read_pos`.
    pub fn getPos(): i32 {
        return _.read_pos;
    }

    /// Reads the byte at `read_pos + forward - backward`.
    pub fn getByte(forward: i32, backward: i32): u8 {
        const idx: usize = @intCast(_.read_pos + forward - backward);
        return _.buf[idx];
    }

    /// Reads the byte at absolute buffer index `pos`.
    pub fn getByteByPos(pos: i32): u8 {
        const idx: usize = @intCast(pos);
        return _.buf[idx];
    }

    /// Reads the byte `backward` positions behind `read_pos`.
    pub fn getByteBackward(backward: i32): u8 {
        const idx: usize = @intCast(_.read_pos - backward);
        return _.buf[idx];
    }

    /// Reads the byte at `read_pos`.
    pub fn getCurrentByte(): u8 {
        const idx: usize = @intCast(_.read_pos);
        return _.buf[idx];
    }

    /// Computes the match length at `read_pos` for LZMA distance `dist` (0-based, i.e. delta = dist + 1)
    /// up to `len_limit`.
    pub fn getMatchLen(dist: i32, len_limit: i32): usize {
        if (len_limit <= 0) return 0;
        const mlen: i32 = extendMatch(_.buf, _.read_pos, 0, dist + 1, len_limit);
        return @intCast(mlen);
    }

    /// Computes the match length at `read_pos + forward` for LZMA distance `dist` up to `len_limit`.
    pub fn getMatchLen2(forward: i32, dist: i32, len_limit: i32): u32 {
        if (len_limit <= 0) return 0;
        const mlen: i32 = extendMatch(_.buf, _.read_pos + forward, 0, dist + 1, len_limit);
        return @intCast(mlen);
    }

    /// Computes the match length with a fast 2-byte rejection check (returns 0 if first 2 bytes differ).
    pub fn getMatchLenFastReject(dist: i32, len_limit: i32): usize {
        if (len_limit < @as(i32, @intCast(MATCH_LEN_MIN))) {
            return 0;
        }
        const match_dist: i32 = dist + 1;
        const rp: usize = @intCast(_.read_pos);
        const md: usize = @intCast(match_dist);
        if (md > rp or rp + 1 >= _.buf.len) {
            return 0;
        }
        if (_.buf[rp] != _.buf[rp - md] or _.buf[rp + 1] != _.buf[rp + 1 - md]) {
            return 0;
        }
        const mlen: i32 = extendMatch(_.buf, _.read_pos, 2, match_dist, len_limit);
        return @intCast(mlen);
    }

    /// Verifies that every match recorded in `matches` accurately matches the window contents.
    pub fn verifyMatches(matches: *const Matches): bool {
        const avail: i32 = _.getAvail();
        const max_l: i32 = @intCast(_.match_len_max);
        const len_limit: i32 = if (avail < max_l) avail else max_l;

        let i: usize = 0;
        const cnt: usize = @intCast(matches.count);
        while (i < cnt) {
            const match_distance: i32 = matches.dist[i] + 1;
            const actual_len: i32 = extendMatch(_.buf, _.read_pos, 0, match_distance, len_limit);
            if (@as(u32, @intCast(actual_len)) != matches.len[i]) {
                return false;
            }
            i += 1;
        }
        return true;
    }

    /// Advances `read_pos` by 1 and returns the remaining available bytes, or `0`
    /// if lookahead is insufficient (incrementing `pending_size` for deferred indexing).
    pub fn movePos(*_, required_for_flushing: i32, required_for_finishing: i32): i32 {
        _.read_pos += 1;
        let avail: i32 = _.write_pos - _.read_pos;
        if (avail < required_for_flushing and (avail < required_for_finishing or !_.finishing)) {
            _.pending_size += 1;
            avail = 0;
        }
        return avail;
    }
}

// ============================================================================
// Hc4MatchFinder (Hash Chain with 4-byte Matching)
// ============================================================================

/// Hash Chain match finder with 4-byte hashing (`lzma_rust2::lz::hc4::Hc4`).
pub struct Hc4MatchFinder {
    pub allocator: std.mem.Allocator,
    pub hash: Hash234,
    pub chain: []i32,
    pub depth_limit: i32,
    pub cyclic_size: i32,
    pub cyclic_pos: i32,
    pub lz_pos: i32,

    /// Returns the estimated memory usage in KiB of `Hc4MatchFinder` for `dict_size`.
    pub static fn getMemUsage(dict_size: u32): u32 {
        return Hash234.getMemUsage(dict_size) + dict_size / (1024 / 4) + 10;
    }

    /// Allocates and initializes a new HC4 match finder.
    pub static fn init(
        allocator: std.mem.Allocator,
        dict_size: u32,
        nice_len: u32,
        depth_limit: i32,
    ): !Hc4MatchFinder {
        const cyc_usize: usize = @as(usize, dict_size) + 1;
        const chain_buf = try unsafe { allocator.alloc(i32, cyc_usize) };
        errdefer { unsafe { allocator.free(chain_buf); } }
        @memset(chain_buf, 0);

        const hash_tbl = try Hash234.init(allocator, dict_size);
        const eff_depth: i32 = if (depth_limit > 0)
            depth_limit
        else
            4 + @as(i32, @intCast(nice_len / 4));
        const cyc_i32: i32 = @intCast(cyc_usize);

        return Hc4MatchFinder {
            allocator: allocator,
            hash: hash_tbl,
            chain: chain_buf,
            depth_limit: eff_depth,
            cyclic_size: cyc_i32,
            cyclic_pos: -1,
            lz_pos: cyc_i32,
        };
    }

    /// Releases the hash tables and chain array.
    pub fn deinit(*_) {
        _.hash.deinit();
        unsafe { _.allocator.free(_.chain); }
    }

    /// Invalidates all previously recorded positions so history starts fresh.
    pub fn reset(*_) {
        if (_.lz_pos < MAX_LZ_POS - _.cyclic_size) {
            _.lz_pos += _.cyclic_size;
        } else {
            _.hash.reset();
            @memset(_.chain, 0);
            _.lz_pos = _.cyclic_size;
        }
    }

    /// Advances the sliding window and cyclic chain cursor by one byte.
    fn movePos(*_, encoder: *LzEncoderData): i32 {
        const avail: i32 = encoder.movePos(HC4_REQUIRED_FLUSHING, HC4_REQUIRED_FINISHING);
        if (avail != 0) {
            _.lz_pos += 1;
            if (_.lz_pos == MAX_LZ_POS) {
                const norm_offset: i32 = MAX_LZ_POS - _.cyclic_size;
                _.hash.normalize(norm_offset);
                normalizePositions(_.chain, norm_offset);
                _.lz_pos -%= norm_offset;
            }
            _.cyclic_pos += 1;
            if (_.cyclic_pos == _.cyclic_size) {
                _.cyclic_pos = 0;
            }
        }
        return avail;
    }

    /// Finds matches at the next position and populates `matches`.
    pub fn findMatches(*_, encoder: *LzEncoderData, matches: *Matches) {
        matches.count = 0;
        let match_len_limit: i32 = @intCast(encoder.match_len_max);
        let nice_len_limit: i32 = @intCast(encoder.nice_len);
        const avail: i32 = _.movePos(encoder);

        if (avail < match_len_limit) {
            if (avail == 0) {
                return;
            }
            match_len_limit = avail;
            if (nice_len_limit > avail) {
                nice_len_limit = avail;
            }
        }

        _.hash.calcHashes(encoder.readBuffer());
        let delta2: i32 = _.lz_pos -% _.hash.getHash2Pos();
        const delta3: i32 = _.lz_pos -% _.hash.getHash3Pos();
        let current_match: i32 = _.hash.getHash4Pos();
        _.hash.updateTables(_.lz_pos);
        const cyc_idx: usize = @intCast(_.cyclic_pos);
        _.chain[cyc_idx] = current_match;

        let len_best: i32 = 0;

        if (delta2 < _.cyclic_size and
            encoder.getByteByPos(encoder.read_pos - delta2) == encoder.getByteByPos(encoder.read_pos))
        {
            len_best = 2;
            matches.len[0] = 2;
            matches.dist[0] = delta2 - 1;
            matches.count = 1;
        }

        if (delta2 != delta3 and
            delta3 < _.cyclic_size and
            encoder.getByte(0, delta3) == encoder.getCurrentByte())
        {
            len_best = 3;
            const c_idx: usize = @intCast(matches.count);
            matches.dist[c_idx] = delta3 - 1;
            matches.count += 1;
            delta2 = delta3;
        }

        if (matches.count > 0) {
            len_best = extendMatch(
                encoder.buf,
                encoder.read_pos,
                len_best,
                delta2,
                match_len_limit,
            );
            const last_idx: usize = @intCast(matches.count - 1);
            matches.len[last_idx] = @intCast(len_best);

            if (len_best >= nice_len_limit) {
                return;
            }
        }

        if (len_best < 3) {
            len_best = 3;
        }

        let depth: i32 = _.depth_limit;
        while (true) {
            const delta: i32 = _.lz_pos - current_match;
            const cur_depth: i32 = depth;
            depth -= 1;
            if (cur_depth == 0 or delta >= _.cyclic_size) {
                return;
            }

            const wrap_add: i32 = if (delta > _.cyclic_pos) _.cyclic_size else 0;
            const chain_idx: usize = @intCast(_.cyclic_pos - delta + wrap_add);
            current_match = _.chain[chain_idx];

            if (encoder.getByte(len_best, delta) == encoder.getByte(len_best, 0) and
                encoder.getByte(0, delta) == encoder.getCurrentByte())
            {
                const len: i32 = extendMatch(
                    encoder.buf,
                    encoder.read_pos,
                    1,
                    delta,
                    match_len_limit,
                );
                if (len > len_best) {
                    len_best = len;
                    const idx: usize = @intCast(matches.count);
                    matches.len[idx] = @intCast(len);
                    matches.dist[idx] = delta - 1;
                    matches.count += 1;

                    if (len >= nice_len_limit) {
                        return;
                    }
                }
            }
        }
    }

    /// Advances the match finder by `len` bytes without recording match candidates.
    pub fn skip(*_, encoder: *LzEncoderData, len: usize) {
        let rem: usize = len;
        while (rem > 0) {
            rem -= 1;
            if (_.movePos(encoder) != 0) {
                _.hash.calcHashes(encoder.readBuffer());
                const cyc_idx: usize = @intCast(_.cyclic_pos);
                _.chain[cyc_idx] = _.hash.getHash4Pos();
                _.hash.updateTables(_.lz_pos);
            }
        }
    }
}

// ============================================================================
// Bt4MatchFinder (Binary Tree with 4-byte Matching)
// ============================================================================

/// Binary Tree match finder with 4-byte hashing (`lzma_rust2::lz::bt4::Bt4`).
pub struct Bt4MatchFinder {
    pub allocator: std.mem.Allocator,
    pub hash: Hash234,
    pub tree: []i32,
    pub depth_limit: i32,
    pub cyclic_size: i32,
    pub cyclic_pos: i32,
    pub lz_pos: i32,

    /// Returns the estimated memory usage in KiB of `Bt4MatchFinder` for `dict_size`.
    pub static fn getMemUsage(dict_size: u32): u32 {
        return Hash234.getMemUsage(dict_size) + dict_size / (1024 / 8) + 10;
    }

    /// Allocates and initializes a new BT4 match finder.
    pub static fn init(
        allocator: std.mem.Allocator,
        dict_size: u32,
        nice_len: u32,
        depth_limit: i32,
    ): !Bt4MatchFinder {
        const cyc_usize: usize = @as(usize, dict_size) + 1;
        const tree_len: usize = cyc_usize * 2;
        const tree_buf = try unsafe { allocator.alloc(i32, tree_len) };
        errdefer { unsafe { allocator.free(tree_buf); } }
        @memset(tree_buf, 0);

        const hash_tbl = try Hash234.init(allocator, dict_size);
        const eff_depth: i32 = if (depth_limit > 0)
            depth_limit
        else
            16 + @as(i32, @intCast(nice_len / 2));
        const cyc_i32: i32 = @intCast(cyc_usize);

        return Bt4MatchFinder {
            allocator: allocator,
            hash: hash_tbl,
            tree: tree_buf,
            depth_limit: eff_depth,
            cyclic_size: cyc_i32,
            cyclic_pos: -1,
            lz_pos: cyc_i32,
        };
    }

    /// Releases the hash tables and binary tree node array.
    pub fn deinit(*_) {
        _.hash.deinit();
        unsafe { _.allocator.free(_.tree); }
    }

    /// Invalidates all previously recorded positions so history starts fresh.
    pub fn reset(*_) {
        if (_.lz_pos < MAX_LZ_POS - _.cyclic_size) {
            _.lz_pos += _.cyclic_size;
        } else {
            _.hash.reset();
            @memset(_.tree, 0);
            _.lz_pos = _.cyclic_size;
        }
    }

    /// Advances the sliding window and cyclic tree cursor by one byte.
    fn movePos(*_, encoder: *LzEncoderData): i32 {
        const nice_i32: i32 = @intCast(encoder.nice_len);
        const avail: i32 = encoder.movePos(nice_i32, BT4_REQUIRED_FINISHING);
        if (avail != 0) {
            _.lz_pos += 1;
            if (_.lz_pos == MAX_LZ_POS) {
                const norm_offset: i32 = MAX_LZ_POS - _.cyclic_size;
                _.hash.normalize(norm_offset);
                normalizePositions(_.tree, norm_offset);
                _.lz_pos -= norm_offset;
            }
            _.cyclic_pos += 1;
            if (_.cyclic_pos == _.cyclic_size) {
                _.cyclic_pos = 0;
            }
        }
        return avail;
    }

    /// Updates the binary search tree at `cyclic_pos` without recording match candidates.
    fn skipTree(
        *_,
        encoder: *LzEncoderData,
        nice_len_limit: i32,
        initial_match: i32,
    ) {
        let current_match: i32 = initial_match;
        let depth: i32 = _.depth_limit;

        let ptr0: i32 = shLeftI32(_.cyclic_pos) + 1;
        let ptr1: i32 = shLeftI32(_.cyclic_pos);
        let len0: i32 = 0;
        let len1: i32 = 0;

        while (true) {
            const delta: i32 = _.lz_pos - current_match;
            if (depth == 0 or delta >= _.cyclic_size) {
                const p0: usize = @intCast(ptr0);
                const p1: usize = @intCast(ptr1);
                _.tree[p0] = 0;
                _.tree[p1] = 0;
                return;
            }
            depth -= 1;

            const pair_selector: i32 = if (delta > _.cyclic_pos) _.cyclic_size else 0;
            const pair: i32 = shLeftI32(_.cyclic_pos - delta + pair_selector);
            let len: i32 = if (len0 < len1) len0 else len1;

            if (encoder.getByteByPos(encoder.read_pos + len - delta) ==
                encoder.getByteByPos(encoder.read_pos + len))
            {
                while (true) {
                    len += 1;
                    if (len == nice_len_limit) {
                        const p1: usize = @intCast(ptr1);
                        const p0: usize = @intCast(ptr0);
                        const pr: usize = @intCast(pair);
                        _.tree[p1] = _.tree[pr];
                        _.tree[p0] = _.tree[pr + 1];
                        return;
                    }
                    if (encoder.getByte(len, delta) != encoder.getByte(len, 0)) {
                        break;
                    }
                }
            }

            if (encoder.getByte(len, delta) < encoder.getByte(len, 0)) {
                const p1: usize = @intCast(ptr1);
                _.tree[p1] = current_match;
                ptr1 = pair + 1;
                const np1: usize = @intCast(ptr1);
                current_match = _.tree[np1];
                len1 = len;
            } else {
                const p0: usize = @intCast(ptr0);
                _.tree[p0] = current_match;
                ptr0 = pair;
                const np0: usize = @intCast(ptr0);
                current_match = _.tree[np0];
                len0 = len;
            }
        }
    }

    /// Finds matches at the next position, updates the binary search tree,
    /// and populates `matches`.
    pub fn findMatches(*_, encoder: *LzEncoderData, matches: *Matches) {
        matches.count = 0;

        let match_len_limit: i32 = @intCast(encoder.match_len_max);
        let nice_len_limit: i32 = @intCast(encoder.nice_len);
        const avail: i32 = _.movePos(encoder);

        if (avail < match_len_limit) {
            if (avail == 0) {
                return;
            }
            match_len_limit = avail;
            if (nice_len_limit > avail) {
                nice_len_limit = avail;
            }
        }

        _.hash.calcHashes(encoder.readBuffer());
        let delta2: i32 = _.lz_pos - _.hash.getHash2Pos();
        const delta3: i32 = _.lz_pos - _.hash.getHash3Pos();
        let current_match: i32 = _.hash.getHash4Pos();
        _.hash.updateTables(_.lz_pos);

        let len_best: i32 = 0;

        // Check 2-byte hash match.
        if (delta2 < _.cyclic_size and
            encoder.getByteBackward(delta2) == encoder.getCurrentByte())
        {
            len_best = 2;
            matches.len[0] = 2;
            matches.dist[0] = delta2 - 1;
            matches.count = 1;
        }

        // Check 3-byte hash match if distinct from the 2-byte match.
        if (delta2 != delta3 and
            delta3 < _.cyclic_size and
            encoder.getByteBackward(delta3) == encoder.getCurrentByte())
        {
            len_best = 3;
            const c_idx: usize = @intCast(matches.count);
            matches.dist[c_idx] = delta3 - 1;
            matches.count += 1;
            delta2 = delta3;
        }

        // Extend the hash match if one was found.
        if (matches.count > 0) {
            len_best = extendMatch(
                encoder.buf,
                encoder.read_pos,
                len_best,
                delta2,
                match_len_limit,
            );
            const last_idx: usize = @intCast(matches.count - 1);
            matches.len[last_idx] = @intCast(len_best);

            if (len_best >= nice_len_limit) {
                _.skipTree(encoder, nice_len_limit, current_match);
                return;
            }
        }

        if (len_best < 3) {
            len_best = 3;
        }

        let depth: i32 = _.depth_limit;
        let ptr0: i32 = shLeftI32(_.cyclic_pos) + 1;
        let ptr1: i32 = shLeftI32(_.cyclic_pos);
        let len0: i32 = 0;
        let len1: i32 = 0;

        while (true) {
            const delta: i32 = _.lz_pos - current_match;
            if (depth == 0 or delta >= _.cyclic_size) {
                const p0: usize = @intCast(ptr0);
                const p1: usize = @intCast(ptr1);
                _.tree[p0] = 0;
                _.tree[p1] = 0;
                return;
            }
            depth -= 1;

            const pair_selector: i32 = if (delta > _.cyclic_pos) _.cyclic_size else 0;
            const pair: i32 = shLeftI32(_.cyclic_pos - delta + pair_selector);

            let len: i32 = if (len0 < len1) len0 else len1;
            len = extendMatch(
                encoder.buf,
                encoder.read_pos,
                len,
                delta,
                match_len_limit,
            );

            if (len > len_best) {
                len_best = len;
                const idx: usize = @intCast(matches.count);
                matches.len[idx] = @intCast(len);
                matches.dist[idx] = delta - 1;
                matches.count += 1;

                if (len >= nice_len_limit) {
                    const p1: usize = @intCast(ptr1);
                    const p0: usize = @intCast(ptr0);
                    const pr: usize = @intCast(pair);
                    _.tree[p1] = _.tree[pr];
                    _.tree[p0] = _.tree[pr + 1];
                    return;
                }
            }

            if (encoder.getByte(len, delta) < encoder.getByte(len, 0)) {
                const p1: usize = @intCast(ptr1);
                _.tree[p1] = current_match;
                ptr1 = pair + 1;
                const np1: usize = @intCast(ptr1);
                current_match = _.tree[np1];
                len1 = len;
            } else {
                const p0: usize = @intCast(ptr0);
                _.tree[p0] = current_match;
                ptr0 = pair;
                const np0: usize = @intCast(ptr0);
                current_match = _.tree[np0];
                len0 = len;
            }
        }
    }

    /// Advances the binary-tree match finder by `len` bytes without recording candidates.
    pub fn skip(*_, encoder: *LzEncoderData, len: usize) {
        let rem: i32 = @intCast(len);
        while (rem > 0) {
            rem -= 1;
            let nice_len_limit: i32 = @intCast(encoder.nice_len);
            const avail: i32 = _.movePos(encoder);
            if (avail < nice_len_limit) {
                if (avail == 0) {
                    continue;
                }
                nice_len_limit = avail;
            }
            _.hash.calcHashes(encoder.readBuffer());
            const current_match: i32 = _.hash.getHash4Pos();
            _.hash.updateTables(_.lz_pos);
            _.skipTree(encoder, nice_len_limit, current_match);
        }
    }
}

// ============================================================================
// LzEncoder (Unified Sliding Window + Match Finder Facade)
// ============================================================================

/// Diagnostic snapshot of an `LzEncoder`'s sliding-window state.
pub struct LzEncoderStats {
    pub mode: MatchFinderMode,
    pub buf_size: usize,
    pub read_pos: i32,
    pub write_pos: i32,
    pub read_limit: i32,
    pub pending_size: u32,
    pub finishing: bool,
    pub last_match_count: u32,
}

/// Complete LZ77 sliding-window encoder pairing `LzEncoderData`, `Matches`,
/// and either an HC4 or BT4 match finder (`lzma_rust2::lz::LzEncoder`).
pub struct LzEncoder {
    pub mode: MatchFinderMode,
    pub data: LzEncoderData,
    pub matches: Matches,
    pub hc4: Hc4MatchFinder?,
    pub bt4: Bt4MatchFinder?,

    /// Returns the estimated total memory usage in KiB for an `LzEncoder`.
    pub static fn getMemoryUsage(
        dict_size: u32,
        extra_size_before: u32,
        extra_size_after: u32,
        match_len_max: u32,
        mf: MatchFinderMode,
    ): u32 {
        const buf_bytes: u32 = getBufSize(
            dict_size,
            extra_size_before,
            extra_size_after,
            match_len_max,
        );
        return divCeilU32(buf_bytes, 1024) + mf.getMemoryUsage(dict_size);
    }

    /// Creates a new `LzEncoder` backed by an HC4 match finder.
    pub static fn initHc4(
        allocator: std.mem.Allocator,
        dict_size: u32,
        extra_size_before: u32,
        extra_size_after: u32,
        nice_len: u32,
        match_len_max: u32,
        depth_limit: i32,
    ): !LzEncoder {
        return try LzEncoder.init(
            allocator,
            MatchFinderMode.Hc4,
            dict_size,
            extra_size_before,
            extra_size_after,
            nice_len,
            match_len_max,
            depth_limit,
        );
    }

    /// Creates a new `LzEncoder` backed by a BT4 match finder.
    pub static fn initBt4(
        allocator: std.mem.Allocator,
        dict_size: u32,
        extra_size_before: u32,
        extra_size_after: u32,
        nice_len: u32,
        match_len_max: u32,
        depth_limit: i32,
    ): !LzEncoder {
        return try LzEncoder.init(
            allocator,
            MatchFinderMode.Bt4,
            dict_size,
            extra_size_before,
            extra_size_after,
            nice_len,
            match_len_max,
            depth_limit,
        );
    }

    /// Creates a new `LzEncoder` using the requested `MatchFinderMode`.
    pub static fn init(
        allocator: std.mem.Allocator,
        mf: MatchFinderMode,
        dict_size: u32,
        extra_size_before: u32,
        extra_size_after: u32,
        nice_len: u32,
        match_len_max: u32,
        depth_limit: i32,
    ): !LzEncoder {
        if (dict_size < DICT_SIZE_MIN or dict_size > mf.maxDictSize()) {
            return LzmaErrorSet.InvalidInput;
        }
        if (nice_len < @as(u32, @intCast(MATCH_LEN_MIN)) or nice_len > match_len_max) {
            return LzmaErrorSet.InvalidInput;
        }

        let enc_data = try LzEncoderData.init(
            allocator,
            dict_size,
            extra_size_before,
            extra_size_after,
            nice_len,
            match_len_max,
        );
        errdefer enc_data.deinit();

        const match_cap: usize = if (nice_len > 1) @intCast(nice_len - 1) else 1;
        let match_buf = try Matches.init(allocator, match_cap);
        errdefer match_buf.deinit();

        switch (mf) {
            MatchFinderMode.Hc4 => {
                const finder = try Hc4MatchFinder.init(
                    allocator,
                    dict_size,
                    nice_len,
                    depth_limit,
                );
                return LzEncoder {
                    mode: MatchFinderMode.Hc4,
                    data: enc_data,
                    matches: match_buf,
                    hc4: finder,
                    bt4: null,
                };
            },
            MatchFinderMode.Bt4 => {
                const finder = try Bt4MatchFinder.init(
                    allocator,
                    dict_size,
                    nice_len,
                    depth_limit,
                );
                return LzEncoder {
                    mode: MatchFinderMode.Bt4,
                    data: enc_data,
                    matches: match_buf,
                    hc4: null,
                    bt4: finder,
                };
            },
        }
    }

    /// Releases all buffers allocated by this `LzEncoder`.
    pub fn deinit(*_) {
        if (_.hc4 != null) {
            _.hc4.?.deinit();
            _.hc4 = null;
        }
        if (_.bt4 != null) {
            _.bt4.?.deinit();
            _.bt4 = null;
        }
        _.matches.deinit();
        _.data.deinit();
    }

    /// Resets the sliding window and match finder state while retaining allocations.
    pub fn reset(*_) {
        _.data.reset();
        _.matches.clear();
        switch (_.mode) {
            MatchFinderMode.Hc4 => {
                if (_.hc4 != null) _.hc4.?.reset();
            },
            MatchFinderMode.Bt4 => {
                if (_.bt4 != null) _.bt4.?.reset();
            },
        }
    }

    /// Dispatches `findMatches` to the active match finder.
    pub fn findMatches(*_) {
        switch (_.mode) {
            MatchFinderMode.Hc4 => {
                if (_.hc4 != null) _.hc4.?.findMatches(&_.data, &_.matches);
            },
            MatchFinderMode.Bt4 => {
                if (_.bt4 != null) _.bt4.?.findMatches(&_.data, &_.matches);
            },
        }
    }

    /// Dispatches `findMatches` and returns a mutable pointer to the populated `Matches`.
    pub fn getMatches(*_): *Matches {
        _.findMatches();
        return &_.matches;
    }

    /// Returns a mutable pointer to the last computed `Matches` without advancing.
    pub fn matchesMut(*_): *Matches {
        return &_.matches;
    }

    /// Returns a const pointer to the last computed `Matches`.
    pub fn matchesConst(*_): *const Matches {
        return &_.matches;
    }

    /// Advances the match finder by `len` bytes without recording match candidates.
    pub fn skip(*_, len: usize) {
        if (len == 0) return;
        switch (_.mode) {
            MatchFinderMode.Hc4 => {
                if (_.hc4 != null) _.hc4.?.skip(&_.data, len);
            },
            MatchFinderMode.Bt4 => {
                if (_.bt4 != null) _.bt4.?.skip(&_.data, len);
            },
        }
    }

    /// Processes any pending lookahead bytes that could not be indexed earlier.
    pub fn processPendingBytes(*_) {
        if (_.data.pending_size > 0 and _.data.read_pos < _.data.read_limit) {
            _.data.read_pos -= @as(i32, @intCast(_.data.pending_size));
            const old_pending: usize = @intCast(_.data.pending_size);
            _.data.pending_size = 0;
            _.skip(old_pending);
        }
    }

    /// Preloads a preset dictionary into the sliding window before encoding begins.
    pub fn setPresetDict(*_, dict_size: u32, preset_dict: []const u8) {
        if (preset_dict.len == 0 or _.data.isStarted() or _.data.write_pos != 0) {
            return;
        }
        const dict_u: usize = @intCast(dict_size);
        const copy_size: usize = if (preset_dict.len < dict_u) preset_dict.len else dict_u;
        const offset: usize = preset_dict.len - copy_size;
        @memcpy(_.data.buf[0..copy_size], preset_dict[offset .. offset + copy_size]);
        _.data.write_pos += @as(i32, @intCast(copy_size));
        _.skip(copy_size);
    }

    /// Copies as many bytes from `input` into the sliding window as space allows,
    /// compacts the window if necessary, processes pending bytes, and returns
    /// the number of bytes consumed from `input`.
    pub fn fillWindow(*_, input: []const u8): usize {
        const buf_size_i32: i32 = @intCast(_.data.buf_size);
        const keep_after_i32: i32 = @intCast(_.data.keep_size_after);
        if (_.data.read_pos >= buf_size_i32 - keep_after_i32) {
            _.data.moveWindow();
        }

        const space_i32: i32 = buf_size_i32 - _.data.write_pos;
        const space: usize = if (space_i32 > 0) @intCast(space_i32) else 0;
        const copy_len: usize = if (input.len > space) space else input.len;

        if (copy_len > 0) {
            const d_start: usize = @intCast(_.data.write_pos);
            @memcpy(_.data.buf[d_start .. d_start + copy_len], input[0..copy_len]);
            _.data.write_pos += @as(i32, @intCast(copy_len));
        }

        if (_.data.write_pos >= keep_after_i32) {
            _.data.read_limit = _.data.write_pos - keep_after_i32;
        }
        _.processPendingBytes();
        return copy_len;
    }

    /// Marks the window as flushing so all buffered bytes can be encoded.
    pub fn setFlushing(*_) {
        _.data.read_limit = _.data.write_pos - 1;
        _.processPendingBytes();
    }

    /// Marks the window as finishing (no further input will be supplied).
    pub fn setFinishing(*_) {
        _.data.read_limit = _.data.write_pos - 1;
        _.data.finishing = true;
        _.processPendingBytes();
    }

    /// Returns `true` if the encoder has started reading input.
    pub fn isStarted(): bool {
        return _.data.isStarted();
    }

    /// Returns `true` if enough data is buffered to emit another symbol.
    pub fn hasEnoughData(already_read_len: i32): bool {
        return _.data.hasEnoughData(already_read_len);
    }

    /// Returns the number of unread bytes available in the sliding window.
    pub fn getAvail(): i32 {
        return _.data.getAvail();
    }

    /// Returns the current window read position.
    pub fn getPos(): i32 {
        return _.data.getPos();
    }

    /// Returns the byte at `read_pos + forward - backward`.
    pub fn getByte(forward: i32, backward: i32): u8 {
        return _.data.getByte(forward, backward);
    }

    /// Returns the byte at absolute window index `pos`.
    pub fn getByteByPos(pos: i32): u8 {
        return _.data.getByteByPos(pos);
    }

    /// Returns the byte `backward` positions behind `read_pos`.
    pub fn getByteBackward(backward: i32): u8 {
        return _.data.getByteBackward(backward);
    }

    /// Returns the byte at `read_pos`.
    pub fn getCurrentByte(): u8 {
        return _.data.getCurrentByte();
    }

    /// Computes the match length at `read_pos` for 0-based LZMA distance `dist`.
    pub fn getMatchLen(dist: i32, len_limit: i32): usize {
        return _.data.getMatchLen(dist, len_limit);
    }

    /// Computes the match length at `read_pos + forward` for 0-based LZMA distance `dist`.
    pub fn getMatchLen2(forward: i32, dist: i32, len_limit: i32): u32 {
        return _.data.getMatchLen2(forward, dist, len_limit);
    }

    /// Computes the match length with fast 2-byte rejection.
    pub fn getMatchLenFastReject(dist: i32, len_limit: i32): usize {
        return _.data.getMatchLenFastReject(dist, len_limit);
    }

    /// Appends `len` uncompressed bytes starting at `read_pos + 1 - backward` to `out`.
    pub fn copyUncompressed(
        out: *std.ArrayList(u8),
        allocator: std.mem.Allocator,
        backward: i32,
        len: usize,
    ): !void {
        try _.data.copyUncompressed(out, allocator, backward, len);
    }

    /// Returns a slice of `len` uncompressed bytes starting at `read_pos + 1 - backward`.
    pub fn copyUncompressedSlice(backward: i32, len: usize): []const u8 {
        return _.data.copyUncompressedSlice(backward, len);
    }

    /// Verifies that all recorded matches correspond to actual buffer bytes.
    pub fn verifyMatches(*_): bool {
        return _.data.verifyMatches(&_.matches);
    }

    /// Returns the unread slice starting at `read_pos`.
    pub fn readBuffer(): []const u8 {
        return _.data.readBuffer();
    }

    /// Returns a diagnostic snapshot of the current sliding-window state.
    pub fn stats(): LzEncoderStats {
        return LzEncoderStats {
            mode: _.mode,
            buf_size: _.data.buf_size,
            read_pos: _.data.read_pos,
            write_pos: _.data.write_pos,
            read_limit: _.data.read_limit,
            pending_size: _.data.pending_size,
            finishing: _.data.finishing,
            last_match_count: _.matches.count,
        };
    }
}

export {
    HASH2_SIZE,
    HASH2_MASK,
    HASH3_SIZE,
    HASH3_MASK,
    HASH4_MIN_SIZE,
    HASH4_MAX_MASK,
    MOVE_BLOCK_ALIGN,
    MOVE_BLOCK_ALIGN_MASK,
    MAX_LZ_POS,
    HC4_REQUIRED_FLUSHING,
    HC4_REQUIRED_FINISHING,
    BT4_REQUIRED_FINISHING,
    HC4_MAX_DICT_SIZE,
    BT4_MAX_DICT_SIZE,
    extendMatchSafe,
    extendMatch,
    getBufSize,
    normalizePositions,
    MatchFinderMode,
    Matches,
    Hash234,
    LzEncoderData,
    Hc4MatchFinder,
    Bt4MatchFinder,
    LzEncoderStats,
    LzEncoder,
};
