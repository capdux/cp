// packages/blake2b-simd/src/guts.cp
// 1:1 port of blake2b_simd 1.0.5 `src/guts.rs` (shared types and block helpers).

import { WORD_BYTES, BLOCKBYTES, BLAKE2BP_DEGREE, copyBytes } from "./constants.cp";

/// Maximum SIMD parallelism degree supported (4-way AVX2-style vectorization).
pub const MAX_DEGREE: usize = 4;

/// Backend implementation platform selector.
pub enum Platform {
    /// Portable scalar 1-way implementation.
    Portable,
    /// 2-way SIMD lane-parallel implementation (SSE4.1-style).
    SSE41,
    /// 4-way SIMD lane-parallel implementation (AVX2-style).
    AVX2,
}

/// Whether a compression call should set the finalization flag on its last block.
pub enum Finalize {
    Yes,
    No,
}

/// Returns true if `f == Finalize.Yes`.
pub fn finalizeYes(f: Finalize): bool {
    return f == Finalize.Yes;
}

/// Whether a compression call represents the last node in its tree level.
pub enum LastNode {
    Yes,
    No,
}

/// Returns true if `ln == LastNode.Yes`.
pub fn lastNodeYes(ln: LastNode): bool {
    return ln == LastNode.Yes;
}

/// Block stride between successive blocks in an input slice.
pub enum Stride {
    /// Sequential BLAKE2b stride (`BLOCKBYTES` = 128).
    Serial,
    /// Parallel BLAKE2bp stride (`4 * BLOCKBYTES` = 512).
    Parallel,
}

/// Returns the byte stride between blocks for the given `Stride`.
pub fn stridePaddedBlockbytes(s: Stride): usize {
    if (s == Stride.Parallel) {
        return BLAKE2BP_DEGREE * BLOCKBYTES;
    }
    return BLOCKBYTES;
}

/// A compression job processed by 1-way, 2-way, or 4-way loops.
pub struct Job {
    /// Remaining input slice to compress for this job.
    pub input: []const u8,
    /// Mutable pointer to the 8-word chaining state.
    pub words: *[8]u64,
    /// Running byte counter before this job's remaining blocks.
    pub count: u128,
    /// Whether this job is the last node in its tree level.
    pub last_node: LastNode,

    pub static fn init(input: []const u8, words: *[8]u64, count: u128, last_node: LastNode): Job {
        return Job {
            input: input,
            words: words,
            count: count,
            last_node: last_node,
        };
    }
}

/// Low 64 bits of the 128-bit byte counter.
pub fn countLow(count: u128): u64 {
    return @as(u64, @intCast(count & 0xFFFFFFFFFFFFFFFF));
}

/// High 64 bits of the 128-bit byte counter.
pub fn countHigh(count: u128): u64 {
    return @as(u64, @intCast(count >> 64));
}

/// Reassemble a 128-bit counter from low and high 64-bit words.
pub fn assembleCount(low: u64, high: u64): u128 {
    return @as(u128, @intCast(low)) | (@as(u128, @intCast(high)) << 64);
}

/// Convert a boolean finalization/last-node flag to a 64-bit all-ones or all-zeros mask word.
pub fn flagWord(flag: bool): u64 {
    return if (flag) 0xFFFFFFFFFFFFFFFF else 0;
}

/// Result of extracting the final block at `offset` from an input slice.
pub struct FinalBlockResult {
    /// Padded 128-byte final block.
    pub block: [BLOCKBYTES]u8,
    /// Number of real input bytes in this block (`0..=BLOCKBYTES`).
    pub block_len: usize,
    /// Whether there are no further blocks after this one for this stride.
    pub should_finalize: bool,
}

/// Pull a full or partial block at `offset` from `input`, zero-padding any partial tail.
///
/// Along with the 128-byte block, returns the number of real input bytes and whether
/// this block is the last block for the given `stride`.
pub fn finalBlock(input: []const u8, offset: usize, stride: Stride): FinalBlockResult {
    const capped_offset = if (offset < input.len) offset else input.len;
    const offset_slice = input[capped_offset..];
    let block: [BLOCKBYTES]u8 = [0; BLOCKBYTES];
    if (offset_slice.len >= BLOCKBYTES) {
        copyBytes(block[0..BLOCKBYTES], offset_slice[0..BLOCKBYTES]);
        const should_fin = offset_slice.len <= stridePaddedBlockbytes(stride);
        return FinalBlockResult {
            block: block,
            block_len: BLOCKBYTES,
            should_finalize: should_fin,
        };
    } else {
        copyBytes(block[0..offset_slice.len], offset_slice);
        return FinalBlockResult {
            block: block,
            block_len: offset_slice.len,
            should_finalize: true,
        };
    }
}

/// Wrapping addition on `u128` byte counters.
pub fn wrappingAddCount(a: u128, b: u128): u128 {
    return a +% b;
}

/// Saturating subtraction on `usize`.
pub fn saturatingSub(a: usize, b: usize): usize {
    return if (a > b) a - b else 0;
}

/// Minimum of two `usize` values.
pub fn minUsize(a: usize, b: usize): usize {
    return if (a < b) a else b;
}
