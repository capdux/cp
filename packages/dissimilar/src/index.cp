// Source: crates.io/dissimilar@1.0.11 (https://github.com/dtolnay/dissimilar, Apache-2.0) | Upstream LOC: 1300 -> CP LOC: 1413 (108.7%)
//
// Diff library with semantic cleanup, based on Google's diff-match-patch.
//
// This library is a 1:1 port of `dissimilar` (itself a port of the Diff
// component of Google's Diff Match Patch). The diff implementation is based on
// Myers' O(ND) diff algorithm and includes semantic cleanups to increase human
// readability by factoring out commonalities which are likely to be
// coincidental.
//
// Diff Match Patch was originally built in 2006 to power Google Docs.

const std = @import("std");
import { CpVec } from "cap:collections";

import { find as findChars, charsSliceEqual } from "./find.cp";
import {
    Range,
    RangeBounds,
    RangeBoundsKind,
    RangePair,
    IndexSpan,
    slice,
    utf8CharLen,
    decodeUtf8Chars,
} from "./range.cp";

export {
    MaximalSuffixResult,
    charsSliceEqual,
    find,
    bytesetCreate,
    bytesetContains,
    maximalSuffix,
} from "./find.cp";

export {
    utf8CharLen,
    decodeUtf8Chars,
    IndexSpan,
    RangeBoundsKind,
    RangeBounds,
    RangePair,
    Range,
    slice,
} from "./range.cp";

/// Discriminant for a diff output `Chunk`.
pub enum ChunkKind {
    Equal,
    Delete,
    Insert,
}

/// A single output chunk from `diff(text1, text2)` borrowing a UTF-8 slice from
/// either `text1` (`Equal`, `Delete`) or `text2` (`Insert`).
///
/// Mirrors `dissimilar::Chunk<'a>`.
pub struct Chunk {
    pub kind: ChunkKind = ChunkKind.Equal;
    pub text: []const u8 = "";

    /// Constructs `Chunk::Equal(text)`.
    pub static fn equal(text: []const u8): Chunk {
        return Chunk { kind: ChunkKind.Equal, text: text };
    }

    /// Constructs `Chunk::Delete(text)`.
    pub static fn delete(text: []const u8): Chunk {
        return Chunk { kind: ChunkKind.Delete, text: text };
    }

    /// Constructs `Chunk::Insert(text)`.
    pub static fn insert(text: []const u8): Chunk {
        return Chunk { kind: ChunkKind.Insert, text: text };
    }

    /// Returns `true` if this chunk is `Chunk::Equal`.
    pub fn isEqual(): bool {
        return _.kind == ChunkKind.Equal;
    }

    /// Returns `true` if this chunk is `Chunk::Delete`.
    pub fn isDelete(): bool {
        return _.kind == ChunkKind.Delete;
    }

    /// Returns `true` if this chunk is `Chunk::Insert`.
    pub fn isInsert(): bool {
        return _.kind == ChunkKind.Insert;
    }

    /// Returns `true` if `self` and `other` have the same variant and identical text.
    pub fn eql(other: Chunk): bool {
        if (_.kind != other.kind) return false;
        return std.mem.eql(u8, _.text, other.text);
    }

    /// Formats this chunk in the Debug style of `dissimilar::Chunk`:
    /// `Equal("...")`, `Delete("...")`, or `Insert("...")`.
    pub fn formatDebug(out: *CpVec<u8>) {
        const name: []const u8 = switch (_.kind) {
            ChunkKind.Equal => "Equal",
            ChunkKind.Delete => "Delete",
            ChunkKind.Insert => "Insert",
        };
        pushBytes(out, name);
        pushBytes(out, "(\"");
        pushEscapedBytes(out, _.text);
        pushBytes(out, "\")");
    }
}

/// Internal diff tag operating on character `Range`s.
enum DiffKind {
    Equal,
    Delete,
    Insert,
}

/// Internal diff entry operating on character `Range`s over `text1` and `text2`.
///
/// Mirrors `dissimilar::Diff<'a, 'b>`.
struct Diff {
    kind: DiffKind = DiffKind.Equal;
    range1: Range;
    range2: Range;

    static fn equal(r1: Range, r2: Range): Diff {
        return Diff {
            kind: DiffKind.Equal,
            range1: r1,
            range2: r2,
        };
    }

    static fn delete(r: Range): Diff {
        return Diff {
            kind: DiffKind.Delete,
            range1: r,
            range2: Range.empty(),
        };
    }

    static fn insert(r: Range): Diff {
        return Diff {
            kind: DiffKind.Insert,
            range1: r,
            range2: Range.empty(),
        };
    }

    fn text(): Range {
        return _.range1;
    }

    fn growLeft(*_, increment: usize) {
        _.range1.offset -= increment;
        _.range1.len += increment;
        if (_.kind == DiffKind.Equal) {
            _.range2.offset -= increment;
            _.range2.len += increment;
        }
    }

    fn growRight(*_, increment: usize) {
        _.range1.len += increment;
        if (_.kind == DiffKind.Equal) {
            _.range2.len += increment;
        }
    }

    fn shiftLeft(*_, increment: usize) {
        _.range1.offset -= increment;
        if (_.kind == DiffKind.Equal) {
            _.range2.offset -= increment;
        }
    }

    fn shiftRight(*_, increment: usize) {
        _.range1.offset += increment;
        if (_.kind == DiffKind.Equal) {
            _.range2.offset += increment;
        }
    }
}

/// Intermediate diff solution holding the full input ranges and current diff sequence.
struct Solution {
    text1: Range;
    text2: Range;
    diffs: CpVec<Diff>;

    fn deinit(*_) {
        _.diffs.deinit();
    }
}

/// Helper: pushes a byte slice onto a `Vec<u8>`.
fn pushBytes(out: *CpVec<u8>, bytes: []const u8) {
    let i: usize = 0;
    while (i < bytes.len) {
        out.push(bytes[i]);
        i += 1;
    }
}

/// Helper: pushes debug-escaped bytes onto `out` (matching Rust's `Debug` for `&str`).
fn pushEscapedBytes(out: *CpVec<u8>, bytes: []const u8) {
    let i: usize = 0;
    while (i < bytes.len) {
        const b = bytes[i];
        if (b == '\\') {
            pushBytes(out, "\\\\");
        } else if (b == '"') {
            pushBytes(out, "\\\"");
        } else if (b == '\n') {
            pushBytes(out, "\\n");
        } else if (b == '\r') {
            pushBytes(out, "\\r");
        } else if (b == '\t') {
            pushBytes(out, "\\t");
        } else {
            out.push(b);
        }
        i += 1;
    }
}

/// Helper: inserts `item` at `index` in a `Vec<Diff>`.
fn vecInsertDiff(vec: *CpVec<Diff>, index: usize, item: Diff) {
    vec.push(item);
    let sl = vec.asMutSlice();
    let i: usize = sl.len - 1;
    while (i > index) {
        sl[i] = sl[i - 1];
        i -= 1;
    }
    sl[index] = item;
}

/// Helper: removes and returns the element at `index` in a `Vec<Diff>`.
fn vecRemoveDiff(vec: *CpVec<Diff>, index: usize): Diff {
    let sl = vec.asMutSlice();
    const removed = sl[index];
    let i: usize = index;
    while (i + 1 < sl.len) {
        sl[i] = sl[i + 1];
        i += 1;
    }
    * = vec.pop();
    return removed;
}

/// Helper: drains elements in `start..end` from a `Vec<Diff>`.
fn vecDrainDiff(vec: *CpVec<Diff>, start: usize, end: usize) {
    if (start >= end || end > vec.len) return;
    const count = end - start;
    let sl = vec.asMutSlice();
    let i: usize = start;
    while (i + count < sl.len) {
        sl[i] = sl[i + count];
        i += 1;
    }
    let k: usize = 0;
    while (k < count) {
        * = vec.pop();
        k += 1;
    }
}

/// Helper: truncates a `Vec<Diff>` to `new_len`.
fn vecTruncateDiff(vec: *CpVec<Diff>, new_len: usize) {
    while (vec.len > new_len) {
        * = vec.pop();
    }
}

/// Helper: appends all elements from `src` into `dst`.
fn vecExtendDiff(dst: *CpVec<Diff>, src: CpVec<Diff>) {
    const sl = src.asSlice();
    let i: usize = 0;
    while (i < sl.len) {
        dst.push(sl[i]);
        i += 1;
    }
}

/// Computes the diff between `text1` and `text2`, applying Myers' diff
/// algorithm followed by character-boundary, semantic, and merge cleanups.
///
/// The returned `Vec<Chunk>` borrows slices directly from `text1` and `text2`.
/// Caller is responsible for calling `.deinit()` on the returned `Vec<Chunk>`.
///
/// Mirrors `dissimilar::diff<'a>(text1: &'a str, text2: &'a str) -> Vec<Chunk<'a>>`.
pub fn diff(text1: []const u8, text2: []const u8): CpVec<Chunk> {
    let chars1 = decodeUtf8Chars(text1);
    defer chars1.deinit();
    let chars2 = decodeUtf8Chars(text2);
    defer chars2.deinit();

    const range1 = Range.new(chars1.asSlice());
    const range2 = Range.new(chars2.asSlice());

    let solution = diffMain(range1, range2);
    defer solution.deinit();

    cleanupCharBoundary(&solution);
    cleanupSemantic(&solution);
    cleanupMerge(&solution);

    let chunks: CpVec<Chunk> = CpVec<Chunk>.new();
    let pos1: usize = 0;
    let pos2: usize = 0;

    const diffs_sl = solution.diffs.asSlice();
    let i: usize = 0;
    while (i < diffs_sl.len) {
        const d = diffs_sl[i];
        switch (d.kind) {
            DiffKind.Equal => {
                const byte_len = d.range1.lenBytes();
                chunks.push(Chunk.equal(text1[pos1..(pos1 + byte_len)]));
                pos1 += byte_len;
                pos2 += byte_len;
            },
            DiffKind.Delete => {
                const byte_len = d.range1.lenBytes();
                chunks.push(Chunk.delete(text1[pos1..(pos1 + byte_len)]));
                pos1 += byte_len;
            },
            DiffKind.Insert => {
                const byte_len = d.range1.lenBytes();
                chunks.push(Chunk.insert(text2[pos2..(pos2 + byte_len)]));
                pos2 += byte_len;
            },
        }
        i += 1;
    }

    return chunks;
}

/// Core diff driver: trims common prefix and suffix, computes middle block diff,
/// restores prefix/suffix, and merges adjacent edits.
///
/// Mirrors `dissimilar::main`.
fn diffMain(input1: Range, input2: Range): Solution {
    const whole1 = input1;
    const whole2 = input2;
    let text1 = input1;
    let text2 = input2;

    // Trim off common prefix.
    const common_prefix_len = commonPrefix(text1, text2);
    const common_prefix_diff = Diff.equal(
        text1.substringTo(common_prefix_len),
        text2.substringTo(common_prefix_len),
    );
    text1 = text1.substringFrom(common_prefix_len);
    text2 = text2.substringFrom(common_prefix_len);

    // Trim off common suffix.
    const common_suffix_len = commonSuffix(text1, text2);
    const common_suffix_diff = Diff.equal(
        text1.substringFrom(text1.len - common_suffix_len),
        text2.substringFrom(text2.len - common_suffix_len),
    );
    text1 = text1.substringTo(text1.len - common_suffix_len);
    text2 = text2.substringTo(text2.len - common_suffix_len);

    // Compute the diff on the middle block.
    let solution = Solution {
        text1: whole1,
        text2: whole2,
        diffs: compute(text1, text2),
    };

    // Restore the prefix and suffix.
    if (common_prefix_len > 0) {
        vecInsertDiff(&solution.diffs, 0, common_prefix_diff);
    }
    if (common_suffix_len > 0) {
        solution.diffs.push(common_suffix_diff);
    }

    cleanupMerge(&solution);

    return solution;
}

/// Find the differences between two texts. Assumes that the texts do not have
/// any common prefix or suffix.
///
/// Mirrors `dissimilar::compute`.
fn compute(text1: Range, text2: Range): CpVec<Diff> {
    let out: CpVec<Diff> = CpVec<Diff>.new();

    if (text1.isEmpty() && text2.isEmpty()) {
        return out;
    }
    if (text1.isEmpty() && !text2.isEmpty()) {
        out.push(Diff.insert(text2));
        return out;
    }
    if (!text1.isEmpty() && text2.isEmpty()) {
        out.push(Diff.delete(text1));
        return out;
    }

    // Check for entire shorter text inside the longer text.
    if (text1.len > text2.len) {
        if (i := text1.findRange(text2)) {
            out.push(Diff.delete(text1.substringTo(i)));
            out.push(Diff.equal(text1.substring(i, i + text2.len), text2));
            out.push(Diff.delete(text1.substringFrom(i + text2.len)));
            return out;
        }
    } else {
        if (i := text2.findRange(text1)) {
            out.push(Diff.insert(text2.substringTo(i)));
            out.push(Diff.equal(text1, text2.substring(i, i + text1.len)));
            out.push(Diff.insert(text2.substringFrom(i + text1.len)));
            return out;
        }
    }

    if (text1.len == 1 || text2.len == 1) {
        // Single character string.
        // After the previous check, the character can't be an equality.
        out.push(Diff.delete(text1));
        out.push(Diff.insert(text2));
        return out;
    }

    out.deinit();
    return bisect(text1, text2);
}

/// Find the 'middle snake' of a diff, split the problem in two and return the
/// recursively constructed diff.
///
/// See Myers 1986 paper: An O(ND) Difference Algorithm and Its Variations.
/// Mirrors `dissimilar::bisect`.
fn bisect(text1: Range, text2: Range): CpVec<Diff> {
    const max_d: usize = (text1.len + text2.len + 1) / 2;
    const v_offset: usize = max_d;
    const v_len: usize = 2 * max_d;

    let v1: CpVec<i64> = CpVec<i64>.new();
    defer v1.deinit();
    let v2: CpVec<i64> = CpVec<i64>.new();
    defer v2.deinit();

    let init_i: usize = 0;
    while (init_i < v_len) {
        v1.push(-1);
        v2.push(-1);
        init_i += 1;
    }

    let v1_sl = v1.asMutSlice();
    let v2_sl = v2.asMutSlice();
    v1_sl[v_offset + 1] = 0;
    v2_sl[v_offset + 1] = 0;

    const text1_len_i64: i64 = @as(i64, @intCast(text1.len));
    const text2_len_i64: i64 = @as(i64, @intCast(text2.len));
    const v_offset_i64: i64 = @as(i64, @intCast(v_offset));
    const v_len_i64: i64 = @as(i64, @intCast(v_len));
    const max_d_i64: i64 = @as(i64, @intCast(max_d));

    const delta: i64 = text1_len_i64 - text2_len_i64;
    // If the total number of characters is odd, then the front path will
    // collide with the reverse path.
    const front = @rem(delta, 2) != 0;

    // Offsets for start and end of k loop.
    // Prevents mapping of space beyond the grid.
    let k1start: i64 = 0;
    let k1end: i64 = 0;
    let k2start: i64 = 0;
    let k2end: i64 = 0;

    let d: i64 = 0;
    while (d < max_d_i64) {
        // Walk the front path one step.
        let k1: i64 = -d + k1start;
        while (k1 <= d - k1end) {
            const k1_offset: usize = @as(usize, @intCast(v_offset_i64 + k1));
            let x1_i64: i64 = 0;
            if (k1 == -d || (k1 != d && v1_sl[k1_offset - 1] < v1_sl[k1_offset + 1])) {
                x1_i64 = v1_sl[k1_offset + 1];
            } else {
                x1_i64 = v1_sl[k1_offset - 1] + 1;
            }
            let x1: usize = @as(usize, @intCast(x1_i64));
            let y1: usize = @as(usize, @intCast(x1_i64 - k1));
            const s1_opt = text1.getFrom(x1);
            const s2_opt = text2.getFrom(y1);
            if (s1_opt != null && s2_opt != null) {
                const advance = commonPrefix(s1_opt.?, s2_opt.?);
                x1 += advance;
                y1 += advance;
            }
            v1_sl[k1_offset] = @as(i64, @intCast(x1));
            if (x1 > text1.len) {
                // Ran off the right of the graph.
                k1end += 2;
            } else if (y1 > text2.len) {
                // Ran off the bottom of the graph.
                k1start += 2;
            } else if (front) {
                const k2_offset: i64 = v_offset_i64 + delta - k1;
                if (k2_offset >= 0 && k2_offset < v_len_i64) {
                    const k2_idx: usize = @as(usize, @intCast(k2_offset));
                    if (v2_sl[k2_idx] != -1) {
                        // Mirror x2 onto top-left coordinate system.
                        const x2: i64 = text1_len_i64 - v2_sl[k2_idx];
                        if (@as(i64, @intCast(x1)) >= x2) {
                            // Overlap detected.
                            return bisectSplit(text1, text2, x1, y1);
                        }
                    }
                }
            }
            k1 += 2;
        }

        // Walk the reverse path one step.
        let k2: i64 = -d + k2start;
        while (k2 <= d - k2end) {
            const k2_offset: usize = @as(usize, @intCast(v_offset_i64 + k2));
            let x2_i64: i64 = 0;
            if (k2 == -d || (k2 != d && v2_sl[k2_offset - 1] < v2_sl[k2_offset + 1])) {
                x2_i64 = v2_sl[k2_offset + 1];
            } else {
                x2_i64 = v2_sl[k2_offset - 1] + 1;
            }
            let x2: usize = @as(usize, @intCast(x2_i64));
            let y2: usize = @as(usize, @intCast(x2_i64 - k2));
            if (x2 < text1.len && y2 < text2.len) {
                const advance = commonSuffix(
                    text1.substringTo(text1.len - x2),
                    text2.substringTo(text2.len - y2),
                );
                x2 += advance;
                y2 += advance;
            }
            v2_sl[k2_offset] = @as(i64, @intCast(x2));
            if (x2 > text1.len) {
                // Ran off the left of the graph.
                k2end += 2;
            } else if (y2 > text2.len) {
                // Ran off the top of the graph.
                k2start += 2;
            } else if (!front) {
                const k1_offset: i64 = v_offset_i64 + delta - k2;
                if (k1_offset >= 0 && k1_offset < v_len_i64) {
                    const k1_idx: usize = @as(usize, @intCast(k1_offset));
                    if (v1_sl[k1_idx] != -1) {
                        const x1: usize = @as(usize, @intCast(v1_sl[k1_idx]));
                        const y1: usize = v_offset + x1 - k1_idx;
                        // Mirror x2 onto top-left coordinate system.
                        const mirrored_x2: usize = text1.len - x2;
                        if (x1 >= mirrored_x2) {
                            // Overlap detected.
                            return bisectSplit(text1, text2, x1, y1);
                        }
                    }
                }
            }
            k2 += 2;
        }

        d += 1;
    }

    // Number of diffs equals number of characters, no commonality at all.
    let fallback: CpVec<Diff> = CpVec<Diff>.new();
    fallback.push(Diff.delete(text1));
    fallback.push(Diff.insert(text2));
    return fallback;
}

/// Given the location of the 'middle snake', split the diff in two parts and recurse.
/// Mirrors `dissimilar::bisect_split`.
fn bisectSplit(text1: Range, text2: Range, x: usize, y: usize): CpVec<Diff> {
    const pair1 = text1.splitAt(x);
    const pair2 = text2.splitAt(y);

    // Compute both diffs serially.
    let sol_a = diffMain(pair1.first, pair2.first);
    let sol_b = diffMain(pair1.second, pair2.second);
    defer sol_b.deinit();

    vecExtendDiff(&sol_a.diffs, sol_b.diffs);
    return sol_a.diffs;
}

/// Determine the length of the common prefix of two `Range`s.
/// Mirrors `dissimilar::common_prefix`.
pub fn commonPrefix(text1: Range, text2: Range): usize {
    const limit = if (text1.len < text2.len) text1.len else text2.len;
    let i: usize = 0;
    while (i < limit) {
        if (text1.charAt(i) != text2.charAt(i)) {
            return i;
        }
        i += 1;
    }
    return limit;
}

/// Determine the length of the common suffix of two `Range`s.
/// Mirrors `dissimilar::common_suffix`.
pub fn commonSuffix(text1: Range, text2: Range): usize {
    const limit = if (text1.len < text2.len) text1.len else text2.len;
    let i: usize = 0;
    while (i < limit) {
        if (text1.charAt(text1.len - 1 - i) != text2.charAt(text2.len - 1 - i)) {
            return i;
        }
        i += 1;
    }
    return limit;
}

/// Determine if the suffix of one string is the prefix of another.
///
/// Returns the number of characters common to the end of the first string and
/// the start of the second string.
/// Mirrors `dissimilar::common_overlap`.
pub fn commonOverlap(input1: Range, input2: Range): usize {
    let text1 = input1;
    let text2 = input2;

    // Eliminate the null case.
    if (text1.isEmpty() || text2.isEmpty()) {
        return 0;
    }
    // Truncate the longer string.
    if (text1.len > text2.len) {
        text1 = text1.substringFrom(text1.len - text2.len);
    } else if (text1.len < text2.len) {
        text2 = text2.substringTo(text1.len);
    }
    // Quick check for the worst case.
    if (charsSliceEqual(slice(text1), slice(text2))) {
        return text1.len;
    }

    // Start by looking for a single character match
    // and increase length until no match is found.
    // Performance analysis: https://neil.fraser.name/news/2010/11/04/
    let best: usize = 0;
    let length: usize = 1;
    while (length <= text1.len) {
        const pattern = text1.substringFrom(text1.len - length);
        const found_opt = text2.findRange(pattern);
        if (found_opt == null) {
            return best;
        }
        const found = found_opt.?;
        length += found;
        if (length > text1.len) {
            return best;
        }
        if (found == 0 || charsSliceEqual(slice(text1.substringFrom(text1.len - length)), slice(text2.substringTo(length)))) {
            best = length;
            length += 1;
        }
    }
    return best;
}

fn isSegmentationBoundary(doc: []const u32, pos: usize): bool {
    // Matches upstream dissimilar: FIXME unicode-segmentation
    * = doc;
    * = pos;
    return true;
}

fn boundaryDown(doc: []const u32, pos: usize): usize {
    let adjust: usize = 0;
    while (!isSegmentationBoundary(doc, pos - adjust)) {
        adjust += 1;
    }
    return adjust;
}

fn boundaryUp(doc: []const u32, pos: usize): usize {
    let adjust: usize = 0;
    while (!isSegmentationBoundary(doc, pos + adjust)) {
        adjust += 1;
    }
    return adjust;
}

fn skipOverlap(prev: Range, range: *Range) {
    const prev_end = prev.offset + prev.len;
    if (prev_end > range.offset) {
        const diff_off = prev_end - range.offset;
        const delta = if (diff_off < range.len) diff_off else range.len;
        range.offset += delta;
        range.len -= delta;
    }
}

/// Adjusts diff chunks so boundaries align to segmentation boundaries.
/// Mirrors `dissimilar::cleanup_char_boundary`.
fn cleanupCharBoundary(solution: *Solution) {
    let read_idx: usize = 0;
    let retain: usize = 0;
    let last_delete = Range.empty();
    let last_insert = Range.empty();

    while (read_idx < solution.diffs.len) {
        let sl = solution.diffs.asMutSlice();
        let d = sl[read_idx];
        read_idx += 1;

        switch (d.kind) {
            DiffKind.Equal => {
                const adj_up = boundaryUp(d.range1.doc, d.range1.offset);
                // If the whole range is sub-character, skip it.
                if (d.range1.len <= adj_up) {
                    continue;
                }
                d.range1.offset += adj_up;
                d.range1.len -= adj_up;
                d.range2.offset += adj_up;
                d.range2.len -= adj_up;
                const adj_down = boundaryDown(d.range1.doc, d.range1.offset + d.range1.len);
                d.range1.len -= adj_down;
                d.range2.len -= adj_down;
                last_delete = Range.empty();
                last_insert = Range.empty();
            },
            DiffKind.Delete => {
                skipOverlap(last_delete, &d.range1);
                if (d.range1.len == 0) {
                    continue;
                }
                const adj_down = boundaryDown(d.range1.doc, d.range1.offset);
                d.range1.offset -= adj_down;
                d.range1.len += adj_down;
                const adj_up = boundaryUp(d.range1.doc, d.range1.offset + d.range1.len);
                d.range1.len += adj_up;
                last_delete = d.range1;
            },
            DiffKind.Insert => {
                skipOverlap(last_insert, &d.range1);
                if (d.range1.len == 0) {
                    continue;
                }
                const adj_down = boundaryDown(d.range1.doc, d.range1.offset);
                d.range1.offset -= adj_down;
                d.range1.len += adj_down;
                const adj_up = boundaryUp(d.range1.doc, d.range1.offset + d.range1.len);
                d.range1.len += adj_up;
                last_insert = d.range1;
            },
        }

        sl[retain] = d;
        retain += 1;
    }

    vecTruncateDiff(&solution.diffs, retain);
}

/// Reduce the number of edits by eliminating semantically trivial equalities.
/// Mirrors `dissimilar::cleanup_semantic`.
fn cleanupSemantic(solution: *Solution) {
    if (solution.diffs.len == 0) {
        return;
    }

    let changes = false;
    let equalities: CpVec<usize> = CpVec<usize>.new(); // Stack/deque of equality indices.
    defer equalities.deinit();

    let has_last_equality = false;
    let last_eq1 = Range.empty();
    let last_eq2 = Range.empty();
    let pointer: usize = 0;

    // Number of characters that changed prior to the equality.
    let len_insertions1: usize = 0;
    let len_deletions1: usize = 0;
    // Number of characters that changed after the equality.
    let len_insertions2: usize = 0;
    let len_deletions2: usize = 0;

    while (pointer < solution.diffs.len) {
        const this_diff = solution.diffs.asSlice()[pointer];
        switch (this_diff.kind) {
            DiffKind.Equal => {
                equalities.push(pointer);
                len_insertions1 = len_insertions2;
                len_deletions1 = len_deletions2;
                len_insertions2 = 0;
                len_deletions2 = 0;
                has_last_equality = true;
                last_eq1 = this_diff.range1;
                last_eq2 = this_diff.range2;
                pointer += 1;
                continue;
            },
            DiffKind.Delete => {
                len_deletions2 += this_diff.range1.len;
            },
            DiffKind.Insert => {
                len_insertions2 += this_diff.range1.len;
            },
        }

        // Eliminate an equality that is smaller or equal to the edits on both
        // sides of it.
        const max1 = if (len_insertions1 > len_deletions1) len_insertions1 else len_deletions1;
        const max2 = if (len_insertions2 > len_deletions2) len_insertions2 else len_deletions2;
        if (has_last_equality && last_eq1.len <= max1 && last_eq1.len <= max2) {
            // Jump back to offending equality.
            pointer = equalities.pop().?;

            // Replace equality with a delete.
            let sl = solution.diffs.asMutSlice();
            sl[pointer] = Diff.delete(last_eq1);
            // Insert a corresponding insert.
            vecInsertDiff(&solution.diffs, pointer + 1, Diff.insert(last_eq2));

            len_insertions1 = 0; // Reset the counters.
            len_insertions2 = 0;
            len_deletions1 = 0;
            len_deletions2 = 0;
            has_last_equality = false;
            changes = true;

            // Throw away the previous equality (it needs to be reevaluated).
            * = equalities.pop();
            if (equalities.len > 0) {
                // There is a safe equality we can fall back to.
                pointer = equalities.asSlice()[equalities.len - 1];
            } else {
                // There are no previous equalities, jump back to the start.
                pointer = 0;
                continue;
            }
        }
        pointer += 1;
    }

    // Normalize the diff.
    if (changes) {
        cleanupMerge(solution);
    }
    cleanupSemanticLossless(solution);

    // Find any overlaps between deletions and insertions.
    // e.g: <del>abcxxx</del><ins>xxxdef</ins>
    //   -> <del>abc</del>xxx<ins>def</ins>
    // e.g: <del>xxxabc</del><ins>defxxx</ins>
    //   -> <ins>def</ins>xxx<del>abc</del>
    // Only extract an overlap if it is as big as the edit ahead or behind it.
    let ptr2: usize = 1;
    while (ptr2 < solution.diffs.len) {
        const prev_diff = solution.diffs.asSlice()[ptr2 - 1];
        const this_diff = solution.diffs.asSlice()[ptr2];
        if (prev_diff.kind == DiffKind.Delete && this_diff.kind == DiffKind.Insert) {
            const deletion = prev_diff.range1;
            const insertion = this_diff.range1;
            const overlap_len1 = commonOverlap(deletion, insertion);
            const overlap_len2 = commonOverlap(insertion, deletion);
            const overlap_min = if (deletion.len < insertion.len) deletion.len else insertion.len;
            if (overlap_len1 >= overlap_len2 && 2 * overlap_len1 >= overlap_min) {
                // Overlap found. Insert an equality and trim the surrounding edits.
                vecInsertDiff(
                    &solution.diffs,
                    ptr2,
                    Diff.equal(
                        deletion.substring(deletion.len - overlap_len1, deletion.len),
                        insertion.substringTo(overlap_len1),
                    ),
                );
                let sl = solution.diffs.asMutSlice();
                sl[ptr2 - 1] = Diff.delete(deletion.substringTo(deletion.len - overlap_len1));
                sl[ptr2 + 1] = Diff.insert(insertion.substringFrom(overlap_len1));
            } else if (overlap_len1 < overlap_len2 && 2 * overlap_len2 >= overlap_min) {
                // Reverse overlap found.
                // Insert an equality and swap and trim the surrounding edits.
                vecInsertDiff(
                    &solution.diffs,
                    ptr2,
                    Diff.equal(
                        deletion.substringTo(overlap_len2),
                        insertion.substring(insertion.len - overlap_len2, insertion.len),
                    ),
                );
                let sl = solution.diffs.asMutSlice();
                sl[ptr2 - 1] = Diff.insert(insertion.substringTo(insertion.len - overlap_len2));
                sl[ptr2 + 1] = Diff.delete(deletion.substringFrom(overlap_len2));
            }
            ptr2 += 1;
        }
        ptr2 += 1;
    }
}

/// Look for single edits surrounded on both sides by equalities which can be
/// shifted sideways to align the edit to a word boundary.
///
/// e.g: `The c<ins>at c</ins>ame.` -> `The <ins>cat </ins>came.`
/// Mirrors `dissimilar::cleanup_semantic_lossless`.
fn cleanupSemanticLossless(solution: *Solution) {
    let pointer: usize = 1;
    while (pointer + 1 < solution.diffs.len) {
        const prev_diff = solution.diffs.asSlice()[pointer - 1];
        const next_diff = solution.diffs.asSlice()[pointer + 1];
        if (prev_diff.kind == DiffKind.Equal && next_diff.kind == DiffKind.Equal) {
            // This is a single edit surrounded by equalities.
            let prev_equal1 = prev_diff.range1;
            let prev_equal2 = prev_diff.range2;
            let next_equal1 = next_diff.range1;
            let next_equal2 = next_diff.range2;
            let edit = solution.diffs.asSlice()[pointer];

            // First, shift the edit as far left as possible.
            const common_offset = commonSuffix(prev_equal1, edit.text());
            const original_prev_len = prev_equal1.len;
            prev_equal1.len -= common_offset;
            prev_equal2.len -= common_offset;
            edit.shiftLeft(common_offset);
            next_equal1.offset -= common_offset;
            next_equal1.len += common_offset;
            next_equal2.offset -= common_offset;
            next_equal2.len += common_offset;

            // Second, step character by character right, looking for the best fit.
            let best_prev1 = prev_equal1;
            let best_prev2 = prev_equal2;
            let best_edit = edit;
            let best_next1 = next_equal1;
            let best_next2 = next_equal2;
            let best_score = cleanupSemanticScore(prev_equal1, edit.text())
                + cleanupSemanticScore(edit.text(), next_equal1);

            while (!edit.text().isEmpty() && !next_equal1.isEmpty() && edit.text().charAt(0) == next_equal1.charAt(0)) {
                prev_equal1.len += 1;
                prev_equal2.len += 1;
                edit.shiftRight(1);
                next_equal1.offset += 1;
                next_equal1.len -= 1;
                next_equal2.offset += 1;
                next_equal2.len -= 1;
                const score = cleanupSemanticScore(prev_equal1, edit.text())
                    + cleanupSemanticScore(edit.text(), next_equal1);
                // The >= encourages trailing rather than leading whitespace on edits.
                if (score >= best_score) {
                    best_score = score;
                    best_prev1 = prev_equal1;
                    best_prev2 = prev_equal2;
                    best_edit = edit;
                    best_next1 = next_equal1;
                    best_next2 = next_equal2;
                }
            }

            if (original_prev_len != best_prev1.len) {
                // We have an improvement, save it back to the diff.
                if (best_next1.isEmpty()) {
                    * = vecRemoveDiff(&solution.diffs, pointer + 1);
                } else {
                    let sl = solution.diffs.asMutSlice();
                    sl[pointer + 1] = Diff.equal(best_next1, best_next2);
                }
                {
                    let sl = solution.diffs.asMutSlice();
                    sl[pointer] = best_edit;
                }
                if (best_prev1.isEmpty()) {
                    * = vecRemoveDiff(&solution.diffs, pointer - 1);
                    pointer -= 1;
                } else {
                    let sl = solution.diffs.asMutSlice();
                    sl[pointer - 1] = Diff.equal(best_prev1, best_prev2);
                }
            }
        }
        pointer += 1;
    }
}

fn isAsciiAlphanumeric(ch: u32): bool {
    return (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9');
}

fn isAsciiWhitespace(ch: u32): bool {
    return ch == ' ' || ch == '\t' || ch == '\n' || ch == '\r' || ch == 0x0C;
}

fn isControl(ch: u32): bool {
    return ch <= 0x1F || (ch >= 0x7F && ch <= 0x9F);
}

const NL_NL: [2]u32 = [10, 10];
const NL_CR_NL: [3]u32 = [10, 13, 10];
const CR_NL_CR_NL: [4]u32 = [13, 10, 13, 10];

/// Given two strings, compute a score representing whether the internal boundary
/// falls on logical boundaries.
///
/// Scores range from 6 (best) to 0 (worst).
/// Mirrors `dissimilar::cleanup_semantic_score`.
fn cleanupSemanticScore(one: Range, two: Range): usize {
    if (one.isEmpty() || two.isEmpty()) {
        // Edges are the best.
        return 6;
    }

    const char1 = one.charAt(one.len - 1);
    const char2 = two.charAt(0);
    const non_alphanumeric1 = !isAsciiAlphanumeric(char1);
    const non_alphanumeric2 = !isAsciiAlphanumeric(char2);
    const whitespace1 = non_alphanumeric1 && isAsciiWhitespace(char1);
    const whitespace2 = non_alphanumeric2 && isAsciiWhitespace(char2);
    const line_break1 = whitespace1 && isControl(char1);
    const line_break2 = whitespace2 && isControl(char2);
    const blank_line1 = line_break1 && (one.endsWithSlice(&NL_NL) || one.endsWithSlice(&NL_CR_NL));
    const blank_line2 = line_break2 && (two.startsWithSlice(&NL_NL) || two.startsWithSlice(&CR_NL_CR_NL));

    if (blank_line1 || blank_line2) {
        // Five points for blank lines.
        return 5;
    } else if (line_break1 || line_break2) {
        // Four points for line breaks.
        return 4;
    } else if (non_alphanumeric1 && !whitespace1 && whitespace2) {
        // Three points for end of sentences.
        return 3;
    } else if (whitespace1 || whitespace2) {
        // Two points for whitespace.
        return 2;
    } else if (non_alphanumeric1 || non_alphanumeric2) {
        // One point for non-alphanumeric.
        return 1;
    }
    return 0;
}

/// Reorder and merge like edit sections. Merge equalities. Any edit section can
/// move as long as it doesn't cross an equality.
/// Mirrors `dissimilar::cleanup_merge`.
fn cleanupMerge(solution: *Solution) {
    while (solution.diffs.len > 0) {
        // Add a dummy entry at the end.
        solution.diffs.push(Diff.equal(
            solution.text1.substringFrom(solution.text1.len),
            solution.text2.substringFrom(solution.text2.len),
        ));

        let pointer: usize = 0;
        let count_delete: usize = 0;
        let count_insert: usize = 0;
        let text_delete = Range.empty();
        let text_insert = Range.empty();

        while (pointer < solution.diffs.len) {
            const this_diff = solution.diffs.asSlice()[pointer];
            switch (this_diff.kind) {
                DiffKind.Insert => {
                    count_insert += 1;
                    if (text_insert.isEmpty()) {
                        text_insert = this_diff.range1;
                    } else {
                        text_insert.len += this_diff.range1.len;
                    }
                },
                DiffKind.Delete => {
                    count_delete += 1;
                    if (text_delete.isEmpty()) {
                        text_delete = this_diff.range1;
                    } else {
                        text_delete.len += this_diff.range1.len;
                    }
                },
                DiffKind.Equal => {
                    const count_both = count_delete + count_insert;
                    if (count_both > 1) {
                        const both_types = count_delete != 0 && count_insert != 0;
                        // Delete the offending records.
                        vecDrainDiff(&solution.diffs, pointer - count_both, pointer);
                        pointer -= count_both;
                        if (both_types) {
                            // Factor out any common prefix.
                            const common_len_pre = commonPrefix(text_insert, text_delete);
                            if (common_len_pre != 0) {
                                if (pointer > 0) {
                                    let sl = solution.diffs.asMutSlice();
                                    sl[pointer - 1].range1.len += common_len_pre;
                                    sl[pointer - 1].range2.len += common_len_pre;
                                } else {
                                    vecInsertDiff(
                                        &solution.diffs,
                                        pointer,
                                        Diff.equal(
                                            text_delete.substringTo(common_len_pre),
                                            text_insert.substringTo(common_len_pre),
                                        ),
                                    );
                                    pointer += 1;
                                }
                                text_insert = text_insert.substringFrom(common_len_pre);
                                text_delete = text_delete.substringFrom(common_len_pre);
                            }
                            // Factor out any common suffix.
                            const common_len_suf = commonSuffix(text_insert, text_delete);
                            if (common_len_suf != 0) {
                                let sl = solution.diffs.asMutSlice();
                                sl[pointer].growLeft(common_len_suf);
                                text_insert.len -= common_len_suf;
                                text_delete.len -= common_len_suf;
                            }
                        }
                        // Insert the merged records.
                        if (!text_delete.isEmpty()) {
                            vecInsertDiff(&solution.diffs, pointer, Diff.delete(text_delete));
                            pointer += 1;
                        }
                        if (!text_insert.isEmpty()) {
                            vecInsertDiff(&solution.diffs, pointer, Diff.insert(text_insert));
                            pointer += 1;
                        }
                    } else if (pointer > 0) {
                        let sl = solution.diffs.asMutSlice();
                        if (sl[pointer - 1].kind == DiffKind.Equal) {
                            // Merge this equality with the previous one.
                            sl[pointer - 1].range1.len += this_diff.range1.len;
                            sl[pointer - 1].range2.len += this_diff.range1.len;
                            * = vecRemoveDiff(&solution.diffs, pointer);
                            pointer -= 1;
                        }
                    }
                    count_insert = 0;
                    count_delete = 0;
                    text_delete = Range.empty();
                    text_insert = Range.empty();
                },
            }
            pointer += 1;
        }

        if (solution.diffs.len > 0 && solution.diffs.asSlice()[solution.diffs.len - 1].text().isEmpty()) {
            * = solution.diffs.pop(); // Remove the dummy entry at the end.
        }

        // Second pass: look for single edits surrounded on both sides by equalities
        // which can be shifted sideways to eliminate an equality.
        // e.g: A<ins>BA</ins>C -> <ins>AB</ins>AC
        let changes = false;
        let ptr2: usize = 1;
        // Intentionally ignore the first and last element (don't need checking).
        while (ptr2 + 1 < solution.diffs.len) {
            const prev_diff = solution.diffs.asSlice()[ptr2 - 1];
            const this_diff = solution.diffs.asSlice()[ptr2];
            const next_diff = solution.diffs.asSlice()[ptr2 + 1];
            if (prev_diff.kind == DiffKind.Equal && next_diff.kind == DiffKind.Equal) {
                // This is a single edit surrounded by equalities.
                if (this_diff.text().endsWithSlice(prev_diff.range1.asSlice())) {
                    // Shift the edit over the previous equality.
                    let sl = solution.diffs.asMutSlice();
                    sl[ptr2].shiftLeft(prev_diff.range1.len);
                    sl[ptr2 + 1].growLeft(prev_diff.range1.len);
                    * = vecRemoveDiff(&solution.diffs, ptr2 - 1); // Delete prev_diff.
                    changes = true;
                } else if (this_diff.text().startsWithSlice(next_diff.range1.asSlice())) {
                    // Shift the edit over the next equality.
                    let sl = solution.diffs.asMutSlice();
                    sl[ptr2 - 1].growRight(next_diff.range1.len);
                    sl[ptr2].shiftRight(next_diff.range1.len);
                    * = vecRemoveDiff(&solution.diffs, ptr2 + 1); // Delete next_diff.
                    changes = true;
                }
            }
            ptr2 += 1;
        }

        // If shifts were made, the diff needs reordering and another shift sweep.
        if (!changes) {
            return;
        }
    }
}
