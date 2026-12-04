// Source: crates.io/bytes (https://github.com/tokio-rs/bytes)
// @cap/bytes::uninit_slice — Uninitialized byte slice wrapper for `BufMut::chunk_mut()`
// 1:1 parity port of crates.io `bytes` v1.11.1 `src/buf/uninit_slice.rs` including
// migrated `impl_index!` macro for all 6 Rust range types.

import { writeStr } from "cap:fmt";
import { SliceRange, bytesCopySlice, fillBytes } from "./error.cp";

// ============================================================================
// IndexRange Trait (migrated `impl_index!` macro from `uninit_slice.rs`)
// ============================================================================

/// Trait abstracting range-based sub-slicing over `UninitSlice`.
///
/// Migrates Rust's `impl_index!(Range, RangeFrom, RangeFull, RangeInclusive, RangeTo, RangeToInclusive)`.
pub trait UninitIndexOps {
    /// Sub-slice using a half-open `Range<usize>` (`start..end`).
    pub fn indexRange(start: usize, end: usize): UninitSlice;
    /// Sub-slice using a `RangeFrom<usize>` (`start..`).
    pub fn indexRangeFrom(start: usize): UninitSlice;
    /// Sub-slice using a `RangeFull` (`..`).
    pub fn indexRangeFull(): UninitSlice;
    /// Sub-slice using a `RangeInclusive<usize>` (`start..=end`).
    pub fn indexRangeInclusive(start: usize, end: usize): UninitSlice;
    /// Sub-slice using a `RangeTo<usize>` (`..end`).
    pub fn indexRangeTo(end: usize): UninitSlice;
    /// Sub-slice using a `RangeToInclusive<usize>` (`..=end`).
    pub fn indexRangeToInclusive(end: usize): UninitSlice;
    /// Sub-slice using a generic `SliceRange`.
    pub fn indexSliceRange(r: SliceRange): UninitSlice;
}

/// Uninitialized byte slice returned by `BufMut::chunk_mut()`.
///
/// The referenced byte slice may be uninitialized. This wrapper provides safe
/// write-only access without exposing uninitialized reads:
///
/// 1. Reading from an `UninitSlice` is disallowed in safe code.
/// 2. Writing initialized bytes via `writeByte` or `copyFromSlice` is safe.
///
/// Mirrors `bytes::buf::UninitSlice`.
@[Debug]
pub struct UninitSlice {
    pub raw: []u8,

    /// Creates an `UninitSlice` wrapping a slice of initialized memory.
    ///
    /// Mirrors `UninitSlice::new(&mut [u8])`.
    pub static fn new(slice: []u8): UninitSlice {
        return UninitSlice { raw: slice };
    }

    /// Creates an `UninitSlice` wrapping a slice of uninitialized memory.
    ///
    /// Mirrors `UninitSlice::uninit(&mut [MaybeUninit<u8>])`.
    pub static fn uninit(slice: []u8): UninitSlice {
        return UninitSlice { raw: slice };
    }

    /// Creates an empty `UninitSlice`.
    pub static fn empty(): UninitSlice {
        let empty_arr: [0]u8 = undefined;
        return UninitSlice { raw: empty_arr[0..0] };
    }

    /// Write a single byte at the specified offset.
    ///
    /// Returns `true` if `index < _.len()`, or `false` if out of bounds.
    /// Mirrors `UninitSlice::write_byte`.
    pub fn writeByte(*_, index: usize, byte: u8): bool {
        if (index >= _.raw.len) {
            return false;
        }
        _.raw[index] = byte;
        return true;
    }

    /// Copies bytes from `src` into `self`.
    ///
    /// Returns `true` if `src.len == _.len()`, or `false` if lengths differ.
    /// Mirrors `UninitSlice::copy_from_slice`.
    pub fn copyFromSlice(*_, src: []const u8): bool {
        if (src.len != _.raw.len) {
            return false;
        }
        bytesCopySlice(_.raw, src, src.len);
        return true;
    }

    /// Copies up to `min(src.len, _.len())` bytes from `src` into `self` and returns
    /// the number of bytes copied.
    pub fn copyPrefixFromSlice(*_, src: []const u8): usize {
        const n = if (src.len < _.raw.len) src.len else _.raw.len;
        bytesCopySlice(_.raw, src, n);
        return n;
    }

    /// Fill the entire slice with a repeated byte value `val`.
    pub fn fill(*_, val: u8) {
        fillBytes(_.raw, val, _.raw.len);
    }

    /// Fill the first `cnt` bytes (clamped to `_.len()`) with `val`, returning bytes written.
    pub fn fillPrefix(*_, val: u8, cnt: usize): usize {
        const n = if (cnt < _.raw.len) cnt else _.raw.len;
        fillBytes(_.raw, val, n);
        return n;
    }

    /// Return the underlying mutable byte slice buffer.
    ///
    /// Mirrors `UninitSlice::as_uninit_slice_mut`.
    pub fn asUninitSliceMut(*_): []u8 {
        return _.raw;
    }

    /// Return the number of bytes in the slice.
    ///
    /// Mirrors `UninitSlice::len`.
    pub fn len(): usize {
        return _.raw.len;
    }

    /// Return `true` if the slice has length 0.
    pub fn isEmpty(): bool {
        return _.raw.len == 0;
    }

    /// Split the slice at `mid`, returning the prefix `0..mid`.
    pub fn prefix(mid: usize): UninitSlice {
        const end = if (mid <= _.raw.len) mid else _.raw.len;
        return UninitSlice { raw: _.raw[0..end] };
    }

    /// Split the slice at `mid`, returning the suffix `mid..len`.
    pub fn suffix(mid: usize): UninitSlice {
        const start = if (mid <= _.raw.len) mid else _.raw.len;
        return UninitSlice { raw: _.raw[start.._.raw.len] };
    }

    /// Format debug representation `"UninitSlice[...]"` into `out` (mirrors `impl fmt::Debug for UninitSlice`).
    pub fn fmtDebug(out: []u8): usize {
        const label: string = "UninitSlice[...]";
        if (label.len > out.len) {
            return 0;
        }
        return writeStr(label, out, 0);
    }
}

/// Migrated `impl_index!` macro for `UninitSlice` covering all 6 Rust range types:
/// `Range<usize>`, `RangeFrom<usize>`, `RangeFull`, `RangeInclusive<usize>`,
/// `RangeTo<usize>`, and `RangeToInclusive<usize>`.
impl UninitIndexOps for UninitSlice {
    pub fn indexRange(start: usize, end: usize): UninitSlice {
        const r = SliceRange.range(start, end).resolve(_.raw.len);
        if (!r.ok) {
            return UninitSlice.empty();
        }
        return UninitSlice { raw: _.raw[r.begin..r.end] };
    }

    pub fn indexRangeFrom(start: usize): UninitSlice {
        const r = SliceRange.rangeFrom(start).resolve(_.raw.len);
        if (!r.ok) {
            return UninitSlice.empty();
        }
        return UninitSlice { raw: _.raw[r.begin..r.end] };
    }

    pub fn indexRangeFull(): UninitSlice {
        return UninitSlice { raw: _.raw[0.._.raw.len] };
    }

    pub fn indexRangeInclusive(start: usize, end: usize): UninitSlice {
        const r = SliceRange.rangeInclusive(start, end).resolve(_.raw.len);
        if (!r.ok) {
            return UninitSlice.empty();
        }
        return UninitSlice { raw: _.raw[r.begin..r.end] };
    }

    pub fn indexRangeTo(end: usize): UninitSlice {
        const r = SliceRange.rangeTo(end).resolve(_.raw.len);
        if (!r.ok) {
            return UninitSlice.empty();
        }
        return UninitSlice { raw: _.raw[r.begin..r.end] };
    }

    pub fn indexRangeToInclusive(end: usize): UninitSlice {
        const r = SliceRange.rangeToInclusive(end).resolve(_.raw.len);
        if (!r.ok) {
            return UninitSlice.empty();
        }
        return UninitSlice { raw: _.raw[r.begin..r.end] };
    }

    pub fn indexSliceRange(r: SliceRange): UninitSlice {
        const res = r.resolve(_.raw.len);
        if (!res.ok) {
            return UninitSlice.empty();
        }
        return UninitSlice { raw: _.raw[res.begin..res.end] };
    }
}
