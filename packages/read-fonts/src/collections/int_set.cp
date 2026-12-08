// Fast paged integer sets, sparse bit sets, bit streams, and range sets.
//
// Ported from `read_fonts::collections::{int_set, range_set}`
// (crates.io/read-fonts@0.47.0).
//
// Used extensively for glyph closure (GSUB/GPOS/COLR), Incremental Font
// Transfer (IFT) sparse bitset decoding, and Unicode/glyph range tracking.

const std = @import("std");
import { FontData, ReadError } from "../font_data.cp";

// ============================================================================
// Constants & Bit Page Layout
// ============================================================================

/// Number of `u64` words in a single `BitPage` (8 * 64 = 512 bits per page).
pub const BIT_PAGE_WORDS: usize = 8;

/// Number of bits stored in a single `BitPage` (512).
pub const BIT_PAGE_SIZE: u32 = 512;

/// Bit shift to convert an integer value into its major page index (`val >> 9`).
pub const BIT_PAGE_SHIFT: u5 = 9;

/// Bit mask to extract the minor bit offset within a page (`val & 511`).
pub const BIT_PAGE_MASK: u32 = 511;

/// Invalid sentinel value used when a set query finds no element.
pub const INVALID_U32: u32 = 0xFFFF_FFFF;

// ============================================================================
// BitPage — Fixed 512-bit Page Backing Store
// ============================================================================

/// A fixed-size 512-bit page (`[8]u64`) storing membership for a contiguous
/// block of 512 unsigned 32-bit integers.
///
/// Mirrors `read_fonts::collections::int_set::bitpage::BitPage`.
pub struct BitPage {
    pub words: [BIT_PAGE_WORDS]u64;
    pub cachedLen: u32;

    /// Empty page with all 512 bits cleared.
    pub static fn newZeroes(): BitPage {
        return BitPage {
            words: [0, 0, 0, 0, 0, 0, 0, 0],
            cachedLen: 0,
        };
    }

    /// Full page with all 512 bits set.
    pub static fn newOnes(): BitPage {
        const all: u64 = 0xFFFF_FFFF_FFFF_FFFF;
        return BitPage {
            words: [all, all, all, all, all, all, all, all],
            cachedLen: BIT_PAGE_SIZE,
        };
    }

    /// Recompute `cachedLen` from the underlying bit words.
    pub fn recomputeLen(*_) {
        let total: u32 = 0;
        let i: usize = 0;
        while (i < BIT_PAGE_WORDS) {
            total += @as(u32, @popCount(_.words[i]));
            i += 1;
        }
        _.cachedLen = total;
    }

    /// Number of set bits in this page.
    pub fn len(): u32 {
        return _.cachedLen;
    }

    /// Returns `true` if no bits are set in this page.
    pub fn isEmpty(): bool {
        return _.cachedLen == 0;
    }

    /// Returns `true` if all 512 bits are set.
    pub fn isFull(): bool {
        return _.cachedLen == BIT_PAGE_SIZE;
    }

    /// Clear all bits in this page.
    pub fn clear(*_) {
        let i: usize = 0;
        while (i < BIT_PAGE_WORDS) {
            _.words[i] = 0;
            i += 1;
        }
        _.cachedLen = 0;
    }

    /// Insert a minor value `val` (`0..512`). Returns `true` if newly inserted.
    pub fn insert(*_, val: u32): bool {
        const minor = val & BIT_PAGE_MASK;
        const wordIdx = @as(usize, minor >> 6);
        const bitMask: u64 = @as(u64, 1) << @as(u6, @truncate(minor & 63));
        const prev = _.words[wordIdx];
        if ((prev & bitMask) != 0) {
            return false;
        }
        _.words[wordIdx] = prev | bitMask;
        _.cachedLen += 1;
        return true;
    }

    /// Remove a minor value `val` (`0..512`). Returns `true` if previously present.
    pub fn remove(*_, val: u32): bool {
        const minor = val & BIT_PAGE_MASK;
        const wordIdx = @as(usize, minor >> 6);
        const bitMask: u64 = @as(u64, 1) << @as(u6, @truncate(minor & 63));
        const prev = _.words[wordIdx];
        if ((prev & bitMask) == 0) {
            return false;
        }
        _.words[wordIdx] = prev & ~bitMask;
        _.cachedLen -= 1;
        return true;
    }

    /// Check whether minor value `val` (`0..512`) is set.
    pub fn contains(val: u32): bool {
        const minor = val & BIT_PAGE_MASK;
        const wordIdx = @as(usize, minor >> 6);
        const bitMask: u64 = @as(u64, 1) << @as(u6, @truncate(minor & 63));
        return (_.words[wordIdx] & bitMask) != 0;
    }

    /// Insert an inclusive range `[rangeStart..=rangeEnd]` within this page (`0..512`).
    pub fn insertRange(*_, rangeStart: u32, rangeEnd: u32) {
        if (rangeStart > rangeEnd || rangeStart >= BIT_PAGE_SIZE) return;
        const clampedLast = if (rangeEnd >= BIT_PAGE_SIZE) BIT_PAGE_SIZE - 1 else rangeEnd;
        const startWord = @as(usize, rangeStart >> 6);
        const endWord = @as(usize, clampedLast >> 6);
        const startBit: u6 = @truncate(rangeStart & 63);
        const endBit: u6 = @truncate(clampedLast & 63);

        if (startWord == endWord) {
            const width = @as(u32, endBit) - @as(u32, startBit) + 1;
            const mask: u64 = if (width >= 64) 0xFFFF_FFFF_FFFF_FFFF else ((@as(u64, 1) << @as(u6, @truncate(width))) - 1) << startBit;
            _.words[startWord] |= mask;
        } else {
            const firstMask: u64 = (~@as(u64, 0)) << startBit;
            _.words[startWord] |= firstMask;
            let w: usize = startWord + 1;
            while (w < endWord) {
                _.words[w] = 0xFFFF_FFFF_FFFF_FFFF;
                w += 1;
            }
            const lastMask: u64 = if (endBit == 63) 0xFFFF_FFFF_FFFF_FFFF else (@as(u64, 1) << @as(u6, @truncate(@as(u32, endBit) + 1))) - 1;
            _.words[endWord] |= lastMask;
        }
        _.recomputeLen();
    }

    /// Remove an inclusive range `[rangeStart..=rangeEnd]` within this page (`0..512`).
    pub fn removeRange(*_, rangeStart: u32, rangeEnd: u32) {
        if (rangeStart > rangeEnd || rangeStart >= BIT_PAGE_SIZE) return;
        const clampedLast = if (rangeEnd >= BIT_PAGE_SIZE) BIT_PAGE_SIZE - 1 else rangeEnd;
        const startWord = @as(usize, rangeStart >> 6);
        const endWord = @as(usize, clampedLast >> 6);
        const startBit: u6 = @truncate(rangeStart & 63);
        const endBit: u6 = @truncate(clampedLast & 63);

        if (startWord == endWord) {
            const width = @as(u32, endBit) - @as(u32, startBit) + 1;
            const mask: u64 = if (width >= 64) 0xFFFF_FFFF_FFFF_FFFF else ((@as(u64, 1) << @as(u6, @truncate(width))) - 1) << startBit;
            _.words[startWord] &= ~mask;
        } else {
            const firstMask: u64 = (~@as(u64, 0)) << startBit;
            _.words[startWord] &= ~firstMask;
            let w: usize = startWord + 1;
            while (w < endWord) {
                _.words[w] = 0;
                w += 1;
            }
            const lastMask: u64 = if (endBit == 63) 0xFFFF_FFFF_FFFF_FFFF else (@as(u64, 1) << @as(u6, @truncate(@as(u32, endBit) + 1))) - 1;
            _.words[endWord] &= ~lastMask;
        }
        _.recomputeLen();
    }

    /// Find the smallest set bit `>= minMinor`, or `null` if none.
    pub fn nextSetBit(minMinor: u32): u32? {
        if (minMinor >= BIT_PAGE_SIZE) return null;
        let w: usize = @as(usize, minMinor >> 6);
        const startBit: u6 = @truncate(minMinor & 63);
        let word = _.words[w] & ((~@as(u64, 0)) << startBit);
        if (word != 0) {
            return @as(u32, @truncate(w * 64)) + @as(u32, @ctz(word));
        }
        w += 1;
        while (w < BIT_PAGE_WORDS) {
            word = _.words[w];
            if (word != 0) {
                return @as(u32, @truncate(w * 64)) + @as(u32, @ctz(word));
            }
            w += 1;
        }
        return null;
    }

    /// Find the smallest set bit in this page, or `null` if empty.
    pub fn first(): u32? {
        return _.nextSetBit(0);
    }

    /// Find the largest set bit in this page, or `null` if empty.
    pub fn last(): u32? {
        let i: usize = BIT_PAGE_WORDS;
        while (i > 0) {
            i -= 1;
            const word = _.words[i];
            if (word != 0) {
                const bit: u32 = 63 - @as(u32, @clz(word));
                return @as(u32, @truncate(i * 64)) + bit;
            }
        }
        return null;
    }

    /// Bitwise union (`self |= other`).
    pub fn unionWith(*_, other: BitPage) {
        let i: usize = 0;
        while (i < BIT_PAGE_WORDS) {
            _.words[i] |= other.words[i];
            i += 1;
        }
        _.recomputeLen();
    }

    /// Bitwise intersection (`self &= other`).
    pub fn intersectWith(*_, other: BitPage) {
        let i: usize = 0;
        while (i < BIT_PAGE_WORDS) {
            _.words[i] &= other.words[i];
            i += 1;
        }
        _.recomputeLen();
    }

    /// Bitwise difference (`self &= ~other`).
    pub fn subtractWith(*_, other: BitPage) {
        let i: usize = 0;
        while (i < BIT_PAGE_WORDS) {
            _.words[i] &= ~other.words[i];
            i += 1;
        }
        _.recomputeLen();
    }

    /// Bitwise symmetric difference (`self ^= other`).
    pub fn symmetricDifferenceWith(*_, other: BitPage) {
        let i: usize = 0;
        while (i < BIT_PAGE_WORDS) {
            _.words[i] ^= other.words[i];
            i += 1;
        }
        _.recomputeLen();
    }

    /// Returns `true` if `self` and `other` share at least one set bit.
    pub fn intersects(other: BitPage): bool {
        let i: usize = 0;
        while (i < BIT_PAGE_WORDS) {
            if ((_.words[i] & other.words[i]) != 0) return true;
            i += 1;
        }
        return false;
    }

    /// Returns `true` if every bit in `self` is also set in `other`.
    pub fn isSubsetOf(other: BitPage): bool {
        let i: usize = 0;
        while (i < BIT_PAGE_WORDS) {
            if ((_.words[i] & ~other.words[i]) != 0) return false;
            i += 1;
        }
        return true;
    }

    /// Equality comparison across all 8 words.
    pub fn eql(other: BitPage): bool {
        if (_.cachedLen != other.cachedLen) return false;
        let i: usize = 0;
        while (i < BIT_PAGE_WORDS) {
            if (_.words[i] != other.words[i]) return false;
            i += 1;
        }
        return true;
    }
}

// ============================================================================
// PageInfo — Maps Major Page Number to Dense Storage Slot
// ============================================================================

/// Entry in `BitSet`'s sorted page directory.
pub struct PageInfo {
    pub majorValue: u32;
    pub pageIndex: u32;
}

// ============================================================================
// BitSet — Paged Sparse BitSet Over `u32` Domain
// ============================================================================

/// High-performance paged bitset for `u32` integers, inspired by HarfBuzz's
/// `hb_set_t` and `read_fonts::collections::int_set::bitset::BitSet`.
///
/// Pages are stored densely in `pages`, while `pageMap` keeps `(majorValue, pageIndex)`
/// sorted by `majorValue` for O(log P) lookup.
pub struct BitSet {
    pub pages: std.ArrayListUnmanaged(BitPage);
    pub pageMap: std.ArrayListUnmanaged(PageInfo);
    pub totalLen: u64;

    pub static fn empty(): BitSet {
        return BitSet {
            pages: std.ArrayListUnmanaged(BitPage).empty,
            pageMap: std.ArrayListUnmanaged(PageInfo).empty,
            totalLen: 0,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.pages.deinit(allocator);
        _.pageMap.deinit(allocator);
        _.totalLen = 0;
    }

    pub fn clear(*_) {
        _.pages.clearRetainingCapacity();
        _.pageMap.clearRetainingCapacity();
        _.totalLen = 0;
    }

    pub fn len(): u64 {
        return _.totalLen;
    }

    pub fn isEmpty(): bool {
        return _.totalLen == 0;
    }

    pub fn pageCount(): usize {
        return _.pageMap.items.len;
    }

    /// Clone this `BitSet` into a freshly allocated copy.
    pub fn clone(allocator: std.mem.Allocator): BitSet! {
        let out = BitSet.empty();
        try out.pages.appendSlice(allocator, _.pages.items);
        try out.pageMap.appendSlice(allocator, _.pageMap.items);
        out.totalLen = _.totalLen;
        return out;
    }

    /// Binary search `pageMap` for `major`. Returns index in `pageMap` if found.
    pub fn findPageMapIndex(major: u32): usize? {
        let lo: usize = 0;
        let hi: usize = _.pageMap.items.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            const cur = _.pageMap.items[mid].majorValue;
            if (cur == major) {
                return mid;
            } else if (cur < major) {
                lo = mid + 1;
            } else {
                hi = mid;
            }
        }
        return null;
    }

    /// Lower-bound insertion index in `pageMap` for `major`.
    fn lowerBoundPageMap(major: u32): usize {
        let lo: usize = 0;
        let hi: usize = _.pageMap.items.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            if (_.pageMap.items[mid].majorValue < major) {
                lo = mid + 1;
            } else {
                hi = mid;
            }
        }
        return lo;
    }

    /// Ensure a page exists for `major` and return its index in `pages`.
    fn ensurePage(*_, allocator: std.mem.Allocator, major: u32): usize! {
        const pos = _.lowerBoundPageMap(major);
        if (pos < _.pageMap.items.len && _.pageMap.items[pos].majorValue == major) {
            return @as(usize, _.pageMap.items[pos].pageIndex);
        }
        const pageIdx: u32 = @as(u32, @truncate(_.pages.items.len));
        try _.pages.append(allocator, BitPage.newZeroes());
        try _.pageMap.insert(allocator, pos, PageInfo {
            majorValue: major,
            pageIndex: pageIdx,
        });
        return @as(usize, pageIdx);
    }

    /// Insert `val` into the set. Returns `true` if newly inserted.
    pub fn insert(*_, allocator: std.mem.Allocator, val: u32): bool! {
        const major = val >> BIT_PAGE_SHIFT;
        const pageIdx = try _.ensurePage(allocator, major);
        const inserted = _.pages.items[pageIdx].insert(val);
        if (inserted) {
            _.totalLen += 1;
        }
        return inserted;
    }

    /// Remove `val` from the set. Returns `true` if previously present.
    pub fn remove(*_, val: u32): bool {
        const major = val >> BIT_PAGE_SHIFT;
        if (mapIdx := _.findPageMapIndex(major)) {
            const pageIdx = @as(usize, _.pageMap.items[mapIdx].pageIndex);
            const removed = _.pages.items[pageIdx].remove(val);
            if (removed) {
                _.totalLen -= 1;
            }
            return removed;
        }
        return false;
    }

    /// Check whether `val` is present in the set.
    pub fn contains(val: u32): bool {
        const major = val >> BIT_PAGE_SHIFT;
        if (mapIdx := _.findPageMapIndex(major)) {
            const pageIdx = @as(usize, _.pageMap.items[mapIdx].pageIndex);
            return _.pages.items[pageIdx].contains(val);
        }
        return false;
    }

    /// Insert inclusive range `[rangeStart..=rangeEnd]`.
    pub fn insertRange(*_, allocator: std.mem.Allocator, rangeStart: u32, rangeEnd: u32): void! {
        if (rangeStart > rangeEnd) return;
        const startMajor = rangeStart >> BIT_PAGE_SHIFT;
        const endMajor = rangeEnd >> BIT_PAGE_SHIFT;
        let major: u32 = startMajor;
        while (true) {
            const loMinor: u32 = if (major == startMajor) rangeStart & BIT_PAGE_MASK else 0;
            const hiMinor: u32 = if (major == endMajor) rangeEnd & BIT_PAGE_MASK else BIT_PAGE_SIZE - 1;
            const pageIdx = try _.ensurePage(allocator, major);
            const prevLen = _.pages.items[pageIdx].len();
            _.pages.items[pageIdx].insertRange(loMinor, hiMinor);
            const newLen = _.pages.items[pageIdx].len();
            _.totalLen += @as(u64, newLen - prevLen);
            if (major == endMajor) break;
            major += 1;
        }
    }

    /// Remove inclusive range `[rangeStart..=rangeEnd]`.
    pub fn removeRange(*_, rangeStart: u32, rangeEnd: u32) {
        if (rangeStart > rangeEnd || _.pageMap.items.len == 0) return;
        const startMajor = rangeStart >> BIT_PAGE_SHIFT;
        const endMajor = rangeEnd >> BIT_PAGE_SHIFT;
        let mapIdx = _.lowerBoundPageMap(startMajor);
        while (mapIdx < _.pageMap.items.len) {
            const info = _.pageMap.items[mapIdx];
            if (info.majorValue > endMajor) break;
            const loMinor: u32 = if (info.majorValue == startMajor) rangeStart & BIT_PAGE_MASK else 0;
            const hiMinor: u32 = if (info.majorValue == endMajor) rangeEnd & BIT_PAGE_MASK else BIT_PAGE_SIZE - 1;
            const pageIdx = @as(usize, info.pageIndex);
            const prevLen = _.pages.items[pageIdx].len();
            _.pages.items[pageIdx].removeRange(loMinor, hiMinor);
            const newLen = _.pages.items[pageIdx].len();
            _.totalLen -= @as(u64, prevLen - newLen);
            mapIdx += 1;
        }
    }

    /// Return the smallest element in the set, or `null` if empty.
    pub fn first(): u32? {
        let i: usize = 0;
        while (i < _.pageMap.items.len) {
            const info = _.pageMap.items[i];
            const page = _.pages.items[@as(usize, info.pageIndex)];
            if (minor := page.first()) {
                return (info.majorValue << BIT_PAGE_SHIFT) | minor;
            }
            i += 1;
        }
        return null;
    }

    /// Return the largest element in the set, or `null` if empty.
    pub fn last(): u32? {
        let i: usize = _.pageMap.items.len;
        while (i > 0) {
            i -= 1;
            const info = _.pageMap.items[i];
            const page = _.pages.items[@as(usize, info.pageIndex)];
            if (minor := page.last()) {
                return (info.majorValue << BIT_PAGE_SHIFT) | minor;
            }
        }
        return null;
    }

    /// Return the smallest element strictly greater than `val`, or `null`.
    pub fn nextAfter(val: u32): u32? {
        if (val == 0xFFFF_FFFF) return null;
        return _.nextFrom(val + 1);
    }

    /// Return the smallest element `>= val`, or `null`.
    pub fn nextFrom(val: u32): u32? {
        const major = val >> BIT_PAGE_SHIFT;
        let mapIdx = _.lowerBoundPageMap(major);
        while (mapIdx < _.pageMap.items.len) {
            const info = _.pageMap.items[mapIdx];
            const page = _.pages.items[@as(usize, info.pageIndex)];
            const minMinor: u32 = if (info.majorValue == major) val & BIT_PAGE_MASK else 0;
            if (minor := page.nextSetBit(minMinor)) {
                return (info.majorValue << BIT_PAGE_SHIFT) | minor;
            }
            mapIdx += 1;
        }
        return null;
    }

    /// In-place union: `self |= other`.
    pub fn unionWith(*_, allocator: std.mem.Allocator, other: BitSet): void! {
        let i: usize = 0;
        while (i < other.pageMap.items.len) {
            const info = other.pageMap.items[i];
            const otherPage = other.pages.items[@as(usize, info.pageIndex)];
            if (!otherPage.isEmpty()) {
                const pageIdx = try _.ensurePage(allocator, info.majorValue);
                const prevLen = _.pages.items[pageIdx].len();
                _.pages.items[pageIdx].unionWith(otherPage);
                const newLen = _.pages.items[pageIdx].len();
                _.totalLen += @as(u64, newLen - prevLen);
            }
            i += 1;
        }
    }

    /// In-place intersection: `self &= other`.
    pub fn intersectWith(*_, other: BitSet) {
        let newTotal: u64 = 0;
        let i: usize = 0;
        while (i < _.pageMap.items.len) {
            const info = _.pageMap.items[i];
            const pageIdx = @as(usize, info.pageIndex);
            if (otherMapIdx := other.findPageMapIndex(info.majorValue)) {
                const otherPage = other.pages.items[@as(usize, other.pageMap.items[otherMapIdx].pageIndex)];
                _.pages.items[pageIdx].intersectWith(otherPage);
                newTotal += @as(u64, _.pages.items[pageIdx].len());
            } else {
                _.pages.items[pageIdx].clear();
            }
            i += 1;
        }
        _.totalLen = newTotal;
    }

    /// In-place difference: `self &= ~other`.
    pub fn subtractWith(*_, other: BitSet) {
        let i: usize = 0;
        while (i < _.pageMap.items.len) {
            const info = _.pageMap.items[i];
            const pageIdx = @as(usize, info.pageIndex);
            if (otherMapIdx := other.findPageMapIndex(info.majorValue)) {
                const otherPage = other.pages.items[@as(usize, other.pageMap.items[otherMapIdx].pageIndex)];
                const prevLen = _.pages.items[pageIdx].len();
                _.pages.items[pageIdx].subtractWith(otherPage);
                const newLen = _.pages.items[pageIdx].len();
                _.totalLen -= @as(u64, prevLen - newLen);
            }
            i += 1;
        }
    }

    /// In-place symmetric difference: `self ^= other`.
    pub fn symmetricDifferenceWith(*_, allocator: std.mem.Allocator, other: BitSet): void! {
        let i: usize = 0;
        while (i < other.pageMap.items.len) {
            const info = other.pageMap.items[i];
            const otherPage = other.pages.items[@as(usize, info.pageIndex)];
            if (!otherPage.isEmpty()) {
                const pageIdx = try _.ensurePage(allocator, info.majorValue);
                const prevLen = _.pages.items[pageIdx].len();
                _.pages.items[pageIdx].symmetricDifferenceWith(otherPage);
                const newLen = _.pages.items[pageIdx].len();
                if (newLen >= prevLen) {
                    _.totalLen += @as(u64, newLen - prevLen);
                } else {
                    _.totalLen -= @as(u64, prevLen - newLen);
                }
            }
            i += 1;
        }
    }

    /// Returns `true` if `self` and `other` have any elements in common.
    pub fn intersects(other: BitSet): bool {
        let i: usize = 0;
        while (i < _.pageMap.items.len) {
            const info = _.pageMap.items[i];
            const page = _.pages.items[@as(usize, info.pageIndex)];
            if (!page.isEmpty()) {
                if (otherMapIdx := other.findPageMapIndex(info.majorValue)) {
                    const otherPage = other.pages.items[@as(usize, other.pageMap.items[otherMapIdx].pageIndex)];
                    if (page.intersects(otherPage)) return true;
                }
            }
            i += 1;
        }
        return false;
    }

    /// Returns `true` if all elements of `self` are contained in `other`.
    pub fn isSubsetOf(other: BitSet): bool {
        if (_.totalLen > other.totalLen) return false;
        let i: usize = 0;
        while (i < _.pageMap.items.len) {
            const info = _.pageMap.items[i];
            const page = _.pages.items[@as(usize, info.pageIndex)];
            if (!page.isEmpty()) {
                if (otherMapIdx := other.findPageMapIndex(info.majorValue)) {
                    const otherPage = other.pages.items[@as(usize, other.pageMap.items[otherMapIdx].pageIndex)];
                    if (!page.isSubsetOf(otherPage)) return false;
                } else {
                    return false;
                }
            }
            i += 1;
        }
        return true;
    }

    /// Create a forward iterator over all set integers in ascending order.
    pub fn iter(): BitSetIter {
        return BitSetIter {
            set: _,
            nextCandidate: 0,
            done: _.isEmpty(),
        };
    }

    /// Collect all set integers into an owned slice.
    pub fn toSlice(allocator: std.mem.Allocator): []u32! {
        let list = std.ArrayListUnmanaged(u32).empty;
        errdefer list.deinit(allocator);
        let it = _.iter();
        while (v := it.next()) {
            try list.append(allocator, v);
        }
        return list.toOwnedSlice(allocator);
    }
}

/// Ascending iterator over elements of a `BitSet`.
pub struct BitSetIter {
    pub set: BitSet;
    pub nextCandidate: u32;
    pub done: bool;

    pub fn next(*_): u32? {
        if (_.done) return null;
        if (val := _.set.nextFrom(_.nextCandidate)) {
            if (val == 0xFFFF_FFFF) {
                _.done = true;
            } else {
                _.nextCandidate = val + 1;
            }
            return val;
        }
        _.done = true;
        return null;
    }
}

// ============================================================================
// IntSet — Invertible Integer Set (`read_fonts::collections::IntSet`)
// ============================================================================

/// A fast, invertible set of `u32` integers (glyph IDs, Unicode codepoints, etc.).
///
/// Mirrors `read_fonts::collections::IntSet<T>` with support for both finite
/// and inverted (co-finite) membership, range insertion/removal, and set algebra.
pub struct IntSet {
    pub bits: BitSet;
    pub inverted: bool;

    /// Construct an empty finite `IntSet`.
    pub static fn empty(): IntSet {
        return IntSet {
            bits: BitSet.empty(),
            inverted: false,
        };
    }

    /// Construct a universal (inverted empty) `IntSet` containing all `u32` values.
    pub static fn all(): IntSet {
        return IntSet {
            bits: BitSet.empty(),
            inverted: true,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.bits.deinit(allocator);
        _.inverted = false;
    }

    pub fn clear(*_) {
        _.bits.clear();
        _.inverted = false;
    }

    /// Invert membership of this set in O(1) time.
    pub fn invert(*_) {
        _.inverted = !_.inverted;
    }

    pub fn isInverted(): bool {
        return _.inverted;
    }

    /// Number of elements for finite sets; returns `null` if inverted.
    pub fn len(): u64? {
        if (_.inverted) return null;
        return _.bits.len();
    }

    pub fn isEmpty(): bool {
        if (_.inverted) return false;
        return _.bits.isEmpty();
    }

    pub fn clone(allocator: std.mem.Allocator): IntSet! {
        return IntSet {
            bits: try _.bits.clone(allocator),
            inverted: _.inverted,
        };
    }

    /// Insert `val` into the set.
    pub fn insert(*_, allocator: std.mem.Allocator, val: u32): bool! {
        if (_.inverted) {
            return _.bits.remove(val);
        }
        return _.bits.insert(allocator, val);
    }

    /// Remove `val` from the set.
    pub fn remove(*_, allocator: std.mem.Allocator, val: u32): bool! {
        if (_.inverted) {
            return _.bits.insert(allocator, val);
        }
        return _.bits.remove(val);
    }

    /// Check whether `val` is a member of this set.
    pub fn contains(val: u32): bool {
        const present = _.bits.contains(val);
        return if (_.inverted) !present else present;
    }

    /// Insert inclusive range `[rangeStart..=rangeEnd]`.
    pub fn insertRange(*_, allocator: std.mem.Allocator, rangeStart: u32, rangeEnd: u32): void! {
        if (_.inverted) {
            _.bits.removeRange(rangeStart, rangeEnd);
        } else {
            try _.bits.insertRange(allocator, rangeStart, rangeEnd);
        }
    }

    /// Remove inclusive range `[rangeStart..=rangeEnd]`.
    pub fn removeRange(*_, allocator: std.mem.Allocator, rangeStart: u32, rangeEnd: u32): void! {
        if (_.inverted) {
            try _.bits.insertRange(allocator, rangeStart, rangeEnd);
        } else {
            _.bits.removeRange(rangeStart, rangeEnd);
        }
    }

    /// Insert all values from a slice.
    pub fn extendSlice(*_, allocator: std.mem.Allocator, vals: []const u32): void! {
        let i: usize = 0;
        while (i < vals.len) {
            * = try _.insert(allocator, vals[i]);
            i += 1;
        }
    }

    /// In-place union: `self |= other`.
    pub fn unionWith(*_, allocator: std.mem.Allocator, other: IntSet): void! {
        if (!_.inverted && !other.inverted) {
            try _.bits.unionWith(allocator, other.bits);
        } else if (_.inverted && other.inverted) {
            // (~A) | (~B) = ~(A & B)
            _.bits.intersectWith(other.bits);
        } else if (_.inverted && !other.inverted) {
            // (~A) | B = ~(A - B)
            _.bits.subtractWith(other.bits);
        } else {
            // A | (~B) = ~(B - A)
            let tmp = try other.bits.clone(allocator);
            tmp.subtractWith(_.bits);
            _.bits.deinit(allocator);
            _.bits = tmp;
            _.inverted = true;
        }
    }

    /// In-place intersection: `self &= other`.
    pub fn intersectWith(*_, allocator: std.mem.Allocator, other: IntSet): void! {
        if (!_.inverted && !other.inverted) {
            _.bits.intersectWith(other.bits);
        } else if (_.inverted && other.inverted) {
            // (~A) & (~B) = ~(A | B)
            try _.bits.unionWith(allocator, other.bits);
        } else if (!_.inverted && other.inverted) {
            // A & (~B) = A - B
            _.bits.subtractWith(other.bits);
        } else {
            // (~A) & B = B - A
            let tmp = try other.bits.clone(allocator);
            tmp.subtractWith(_.bits);
            _.bits.deinit(allocator);
            _.bits = tmp;
            _.inverted = false;
        }
    }

    /// Return the first (smallest) element of a finite set, or `null`.
    pub fn first(): u32? {
        if (!_.inverted) {
            return _.bits.first();
        }
        let v: u32 = 0;
        while (true) {
            if (!_.bits.contains(v)) return v;
            if (v == 0xFFFF_FFFF) return null;
            v += 1;
        }
    }

    /// Return the last (largest) element of a finite set, or `null`.
    pub fn last(): u32? {
        if (!_.inverted) {
            return _.bits.last();
        }
        let v: u32 = 0xFFFF_FFFF;
        while (true) {
            if (!_.bits.contains(v)) return v;
            if (v == 0) return null;
            v -= 1;
        }
    }

    /// Forward iterator over a finite `IntSet`.
    pub fn iter(): BitSetIter {
        return _.bits.iter();
    }

    /// Collect all contiguous inclusive ranges `[start..=end]` in this finite set.
    pub fn toRanges(allocator: std.mem.Allocator): []U32Range! {
        let out = std.ArrayListUnmanaged(U32Range).empty;
        errdefer out.deinit(allocator);
        if (_.inverted) return out.toOwnedSlice(allocator);
        let it = _.bits.iter();
        let hasCur: bool = false;
        let curStart: u32 = 0;
        let curEnd: u32 = 0;
        while (v := it.next()) {
            if (!hasCur) {
                curStart = v;
                curEnd = v;
                hasCur = true;
            } else if (v == curEnd + 1) {
                curEnd = v;
            } else {
                try out.append(allocator, U32Range { start: curStart, end: curEnd });
                curStart = v;
                curEnd = v;
            }
        }
        if (hasCur) {
            try out.append(allocator, U32Range { start: curStart, end: curEnd });
        }
        return out.toOwnedSlice(allocator);
    }
}

// ============================================================================
// InputBitStream & OutputBitStream — IFT Sparse Bitset Bit-Level I/O
// ============================================================================

/// Branching factor for IFT sparse bitset trees.
pub enum BranchFactor {
    Two,
    Four,
    Eight,
    ThirtyTwo,

    pub fn factor(): u32 {
        return switch (_) {
            BranchFactor.Two => 2,
            BranchFactor.Four => 4,
            BranchFactor.Eight => 8,
            BranchFactor.ThirtyTwo => 32,
        };
    }

    pub fn bitsPerNode(): u32 {
        return _.factor();
    }

    pub static fn fromHeaderBits(bits: u8): BranchFactor {
        return switch (bits & 0x03) {
            0 => BranchFactor.Two,
            1 => BranchFactor.Four,
            2 => BranchFactor.Eight,
            else => BranchFactor.ThirtyTwo,
        };
    }

    pub fn toHeaderBits(): u8 {
        return switch (_) {
            BranchFactor.Two => 0,
            BranchFactor.Four => 1,
            BranchFactor.Eight => 2,
            BranchFactor.ThirtyTwo => 3,
        };
    }
}

/// Bit-level reader used for decoding IFT SparseBitSet binary payloads.
///
/// Mirrors `read_fonts::collections::int_set::input_bit_stream::InputBitStream`.
pub struct InputBitStream {
    pub bytes: []const u8;
    pub bytePos: usize;
    pub bitOffset: u3;
    pub branchFactor: BranchFactor;

    pub static fn new(bytes: []const u8, branchFactor: BranchFactor): InputBitStream {
        return InputBitStream {
            bytes: bytes,
            bytePos: 0,
            bitOffset: 0,
            branchFactor: branchFactor,
        };
    }

    pub fn remainingBits(): usize {
        if (_.bytePos >= _.bytes.len) return 0;
        return (_.bytes.len - _.bytePos) * 8 - @as(usize, _.bitOffset);
    }

    pub fn isEmpty(): bool {
        return _.remainingBits() == 0;
    }

    /// Read `count` bits (1..=32) in LSB-first order as used by IFT sparse bitsets.
    pub fn readBits(*_, count: u32): u32? {
        if (count == 0 || count > 32) return null;
        if (_.remainingBits() < @as(usize, count)) return null;
        let result: u32 = 0;
        let outBit: u5 = 0;
        let rem: u32 = count;
        while (rem > 0) {
            const curByte = _.bytes[_.bytePos];
            const bit: u32 = @as(u32, (curByte >> _.bitOffset) & 1);
            result |= bit << outBit;
            if (_.bitOffset == 7) {
                _.bitOffset = 0;
                _.bytePos += 1;
            } else {
                _.bitOffset += 1;
            }
            if (rem > 1) {
                outBit += 1;
            }
            rem -= 1;
        }
        return result;
    }

    /// Read the next node according to `branchFactor`.
    pub fn nextNode(*_): u32? {
        return _.readBits(_.branchFactor.bitsPerNode());
    }

    /// Read a single byte aligned to the next byte boundary.
    pub fn readAlignedByte(*_): u8? {
        if (_.bitOffset != 0) {
            _.bitOffset = 0;
            _.bytePos += 1;
        }
        if (_.bytePos >= _.bytes.len) return null;
        const b = _.bytes[_.bytePos];
        _.bytePos += 1;
        return b;
    }
}

/// Bit-level writer used for encoding IFT SparseBitSet binary payloads.
///
/// Mirrors `read_fonts::collections::int_set::output_bit_stream::OutputBitStream`.
pub struct OutputBitStream {
    pub bytes: std.ArrayListUnmanaged(u8);
    pub currentByte: u8;
    pub bitOffset: u3;
    pub hasPendingByte: bool;
    pub branchFactor: BranchFactor;

    pub static fn new(branchFactor: BranchFactor): OutputBitStream {
        return OutputBitStream {
            bytes: std.ArrayListUnmanaged(u8).empty,
            currentByte: 0,
            bitOffset: 0,
            hasPendingByte: false,
            branchFactor: branchFactor,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.bytes.deinit(allocator);
    }

    /// Write `count` bits (1..=32) in LSB-first order.
    pub fn writeBits(*_, allocator: std.mem.Allocator, value: u32, count: u32): void! {
        let i: u32 = 0;
        while (i < count) {
            const bit: u8 = @as(u8, @truncate((value >> @as(u5, @truncate(i))) & 1));
            _.currentByte |= bit << _.bitOffset;
            _.hasPendingByte = true;
            if (_.bitOffset == 7) {
                try _.bytes.append(allocator, _.currentByte);
                _.currentByte = 0;
                _.bitOffset = 0;
                _.hasPendingByte = false;
            } else {
                _.bitOffset += 1;
            }
            i += 1;
        }
    }

    /// Write a tree node using `branchFactor` bits.
    pub fn writeNode(*_, allocator: std.mem.Allocator, node: u32): void! {
        try _.writeBits(allocator, node, _.branchFactor.bitsPerNode());
    }

    /// Flush any partially-filled byte and return the owned encoded byte slice.
    pub fn finish(*_, allocator: std.mem.Allocator): []u8! {
        if (_.hasPendingByte) {
            try _.bytes.append(allocator, _.currentByte);
            _.currentByte = 0;
            _.bitOffset = 0;
            _.hasPendingByte = false;
        }
        return _.bytes.toOwnedSlice(allocator);
    }
}

// ============================================================================
// SparseBitSet — IFT Hierarchical Sparse Bitset Decoder
// ============================================================================

/// Queue node used during breadth-first decoding of an IFT SparseBitSet.
struct SparseDecodeNode {
    base: u64;
    height: u8;
}

/// Decodes an Incremental Font Transfer (IFT) sparse bitset into an `IntSet`.
///
/// Format per W3C IFT specification:
/// - Byte 0: bits 0..1 = branch factor (0->2, 1->4, 2->8, 3->32),
///           bits 2..6 = tree height (0..31), bit 7 = reserved (0).
/// - Remaining bytes: BFS-ordered bit stream of tree nodes.
pub struct SparseBitSet {
    pub static fn decode(allocator: std.mem.Allocator, data: []const u8): IntSet! {
        let out = IntSet.empty();
        errdefer out.deinit(allocator);
        if (data.len == 0) {
            return out;
        }
        const header = data[0];
        const bf = BranchFactor.fromHeaderBits(header);
        const height: u8 = (header >> 2) & 0x1F;
        if (height == 0) {
            return out;
        }
        let stream = InputBitStream.new(data[1..data.len], bf);
        let queue = std.ArrayListUnmanaged(SparseDecodeNode).empty;
        defer queue.deinit(allocator);

        try queue.append(allocator, SparseDecodeNode { base: 0, height: height });
        let qHead: usize = 0;
        const factor: u64 = @as(u64, bf.factor());

        while (qHead < queue.items.len) {
            const item = queue.items[qHead];
            qHead += 1;
            const nodeBits = stream.nextNode() orelse return ReadError.MalformedData;

            if (item.height == 1) {
                // Leaf level: each set bit corresponds to a member value.
                if (nodeBits == 0) {
                    // All-ones shorthand per IFT spec: 0 node at non-empty position means full subtree!
                    const start = item.base;
                    const end = start + factor - 1;
                    if (start <= 0xFFFF_FFFF) {
                        const clampedEnd: u32 = if (end > 0xFFFF_FFFF) 0xFFFF_FFFF else @as(u32, @truncate(end));
                        try out.insertRange(allocator, @as(u32, @truncate(start)), clampedEnd);
                    }
                } else {
                    let b: u32 = 0;
                    while (b < bf.factor()) {
                        if (((nodeBits >> @as(u5, @truncate(b))) & 1) != 0) {
                            const val = item.base + @as(u64, b);
                            if (val <= 0xFFFF_FFFF) {
                                * = try out.insert(allocator, @as(u32, @truncate(val)));
                            }
                        }
                        b += 1;
                    }
                }
            } else {
                // Internal node: compute child span = factor^(height - 1).
                let childSpan: u64 = 1;
                let h: u8 = 1;
                while (h < item.height) {
                    childSpan *= factor;
                    h += 1;
                }
                if (nodeBits == 0) {
                    // All-ones subtree shorthand.
                    const subtreeSpan = childSpan * factor;
                    if (item.base <= 0xFFFF_FFFF) {
                        const end = item.base + subtreeSpan - 1;
                        const clampedEnd: u32 = if (end > 0xFFFF_FFFF) 0xFFFF_FFFF else @as(u32, @truncate(end));
                        try out.insertRange(allocator, @as(u32, @truncate(item.base)), clampedEnd);
                    }
                } else {
                    let b: u32 = 0;
                    while (b < bf.factor()) {
                        if (((nodeBits >> @as(u5, @truncate(b))) & 1) != 0) {
                            try queue.append(allocator, SparseDecodeNode {
                                base: item.base + @as(u64, b) * childSpan,
                                height: item.height - 1,
                            });
                        }
                        b += 1;
                    }
                }
            }
        }
        return out;
    }
}

// ============================================================================
// U32Range & RangeSet — Sorted Disjoint Inclusive Range Collection
// ============================================================================

/// Inclusive unsigned 32-bit range `[start..=end]`.
pub struct U32Range {
    pub start: u32;
    pub end: u32;

    pub static fn single(val: u32): U32Range {
        return U32Range { start: val, end: val };
    }

    pub static fn new(start: u32, end: u32): U32Range {
        return U32Range { start: start, end: end };
    }

    pub fn contains(val: u32): bool {
        return val >= _.start && val <= _.end;
    }

    pub fn len(): u64 {
        if (_.end < _.start) return 0;
        return @as(u64, _.end - _.start) + 1;
    }

    pub fn overlapsOrAdjacent(other: U32Range): bool {
        if (_.end < other.start) {
            return other.start - _.end <= 1;
        }
        if (other.end < _.start) {
            return _.start - other.end <= 1;
        }
        return true;
    }

    pub fn eql(other: U32Range): bool {
        return _.start == other.start && _.end == other.end;
    }
}

/// Compact sorted collection of non-overlapping, non-adjacent inclusive `U32Range`s.
///
/// Mirrors `read_fonts::collections::RangeSet<T>`.
pub struct RangeSet {
    pub ranges: std.ArrayListUnmanaged(U32Range);

    pub static fn empty(): RangeSet {
        return RangeSet {
            ranges: std.ArrayListUnmanaged(U32Range).empty,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.ranges.deinit(allocator);
    }

    pub fn clear(*_) {
        _.ranges.clearRetainingCapacity();
    }

    pub fn isEmpty(): bool {
        return _.ranges.items.len == 0;
    }

    pub fn rangeCount(): usize {
        return _.ranges.items.len;
    }

    /// Total number of integer values covered by all ranges.
    pub fn totalCount(): u64 {
        let sum: u64 = 0;
        let i: usize = 0;
        while (i < _.ranges.items.len) {
            sum += _.ranges.items[i].len();
            i += 1;
        }
        return sum;
    }

    /// Binary search check for membership of `val`.
    pub fn contains(val: u32): bool {
        let lo: usize = 0;
        let hi: usize = _.ranges.items.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            const r = _.ranges.items[mid];
            if (val < r.start) {
                hi = mid;
            } else if (val > r.end) {
                lo = mid + 1;
            } else {
                return true;
            }
        }
        return false;
    }

    /// Insert a single value `val`, merging with adjacent ranges if possible.
    pub fn insert(*_, allocator: std.mem.Allocator, val: u32): void! {
        try _.insertRange(allocator, val, val);
    }

    /// Insert an inclusive range `[start..=end]`, coalescing any overlapping or adjacent ranges.
    pub fn insertRange(*_, allocator: std.mem.Allocator, start: u32, end: u32): void! {
        if (start > end) return;
        let newStart = start;
        let newEnd = end;
        let insertIdx: usize = 0;

        // Skip ranges strictly before and non-adjacent to newStart.
        while (insertIdx < _.ranges.items.len) {
            const r = _.ranges.items[insertIdx];
            if (r.end < newStart && newStart - r.end > 1) {
                insertIdx += 1;
            } else {
                break;
            }
        }

        // Merge all overlapping or adjacent ranges.
        let mergeEndIdx = insertIdx;
        while (mergeEndIdx < _.ranges.items.len) {
            const r = _.ranges.items[mergeEndIdx];
            if (newEnd < r.start && r.start - newEnd > 1) {
                break;
            }
            if (r.start < newStart) newStart = r.start;
            if (r.end > newEnd) newEnd = r.end;
            mergeEndIdx += 1;
        }

        const merged = U32Range { start: newStart, end: newEnd };
        if (mergeEndIdx == insertIdx) {
            try _.ranges.insert(allocator, insertIdx, merged);
        } else {
            _.ranges.items[insertIdx] = merged;
            const removeCount = mergeEndIdx - insertIdx - 1;
            if (removeCount > 0) {
                let dst = insertIdx + 1;
                let src = mergeEndIdx;
                while (src < _.ranges.items.len) {
                    _.ranges.items[dst] = _.ranges.items[src];
                    dst += 1;
                    src += 1;
                }
                _.ranges.items.len -= removeCount;
            }
        }
    }

    /// Return the slice of sorted disjoint ranges.
    pub fn asSlice(): []const U32Range {
        return _.ranges.items;
    }
}
