// imgref/src/ops.cp — Pixel/row indexing operations, PartialEq/Eq comparisons, and deterministic hashing.
// Ported 1:1 from crates.io/imgref@1.12.3 `src/ops.rs` and `src/traits.rs`.

import {
    ImgRef,
    ImgRefMut,
    ImgVec,
    MAX_DIMENSION,
} from "./img.cp";

/// Cold panic helper when row indexing is out of bounds (`ops::index_fail`).
pub fn indexFail(row_idx: usize): noreturn {
    * = row_idx;
    @panic("row is out of range");
}

/// Reads a pixel at `(x, y)` from an `ImgRef<T>` (`ops::Index<(usize, usize)>`).
///
/// Coordinates may index into stride padding as long as `x < img.stride()`.
pub fn indexPixel(comptime T: type, img: ImgRef<T>, x: usize, y: usize): T {
    const s = img.stride();
    if (x >= s) {
        @panic("x coordinate exceeds stride");
    }
    return img.buf()[y * s + x];
}

/// Reads a pixel at `(x, y)` with `u32` coordinates from an `ImgRef<T>` (`ops::Index<(u32, u32)>`).
pub fn indexPixelU32(comptime T: type, img: ImgRef<T>, x: u32, y: u32): T {
    const s = img.stride();
    if (s > MAX_DIMENSION) {
        @panic("stride exceeds u32 range");
    }
    return indexPixel(T, img, @as(usize, @intCast(x)), @as(usize, @intCast(y)));
}

/// Returns a mutable pointer to pixel `(x, y)` in an `ImgRefMut<T>` (`ops::IndexMut<(usize, usize)>`).
pub fn indexPixelMut(comptime T: type, img: *ImgRefMut<T>, x: usize, y: usize): *T {
    const s = img.stride();
    if (x >= s) {
        @panic("x coordinate exceeds stride");
    }
    return &img.bufMut()[y * s + x];
}

/// Returns a mutable pointer to pixel `(x, y)` with `u32` coordinates in an `ImgRefMut<T>`.
pub fn indexPixelU32Mut(comptime T: type, img: *ImgRefMut<T>, x: u32, y: u32): *T {
    const s = img.stride();
    if (s > MAX_DIMENSION) {
        @panic("stride exceeds u32 range");
    }
    return indexPixelMut(T, img, @as(usize, @intCast(x)), @as(usize, @intCast(y)));
}

/// Takes the `row_idx`-th row of an `ImgRef<T>` as a slice of length `width()` (`ops::Index<usize>`).
pub fn indexRow(comptime T: type, img: ImgRef<T>, row_idx: usize): []const T {
    const s = img.stride();
    const w = img.width();
    const start = row_idx * s;
    const data = img.buf();
    if (start + w > data.len) {
        indexFail(row_idx);
    }
    return data[start..(start + w)];
}

/// Takes the `row_idx`-th row of an `ImgRefMut<T>` as a mutable slice of length `width()`.
pub fn indexRowMut(comptime T: type, img: *ImgRefMut<T>, row_idx: usize): []T {
    const s = img.stride();
    const w = img.width();
    const start = row_idx * s;
    let data = img.bufMut();
    if (start + w > data.len) {
        indexFail(row_idx);
    }
    return data[start..(start + w)];
}

/// Checked pixel lookup returning `null` if `(x, y)` is outside `(width, height)`.
pub fn getPixelChecked(comptime T: type, img: ImgRef<T>, x: usize, y: usize): T? {
    if (x >= img.width() || y >= img.height()) {
        return null;
    }
    const idx = y * img.stride() + x;
    if (idx >= img.buf().len) {
        return null;
    }
    return img.buf()[idx];
}

/// Checked row lookup returning `null` if `row_idx >= height()`.
pub fn getRowChecked(comptime T: type, img: ImgRef<T>, row_idx: usize): ([]const T)? {
    if (row_idx >= img.height()) {
        return null;
    }
    const start = row_idx * img.stride();
    const w = img.width();
    if (start + w > img.buf().len) {
        return null;
    }
    return img.buf()[start..(start + w)];
}

/// Compares two `ImgRef<T>` views for logical pixel equality, ignoring stride and padding
/// (`PartialEq<ImgRef<U>> for ImgRef<T>`).
pub fn imgRefEql(comptime T: type, a: ImgRef<T>, b: ImgRef<T>): bool {
    if (a.inner_width != b.inner_width || a.inner_height != b.inner_height) {
        return false;
    }
    let rows_a = a.rows();
    let rows_b = b.rows();
    while (ra := rows_a.next()) {
        const rb = rows_b.next() orelse return false;
        if (ra.len != rb.len) {
            return false;
        }
        let i: usize = 0;
        while (i < ra.len) {
            if (!std.meta.eql(ra[i], rb[i])) {
                return false;
            }
            i += 1;
        }
    }
    return rows_b.next() == null;
}

/// Compares two `ImgRefMut<T>` views for logical pixel equality (`PartialEq<ImgRefMut>`).
pub fn imgRefMutEql(comptime T: type, a: ImgRefMut<T>, b: ImgRefMut<T>): bool {
    return imgRefEql(T, a.asRef(), b.asRef());
}

/// Compares two `ImgVec<T>` images for logical pixel equality (`PartialEq<ImgVec>`).
pub fn imgVecEql(comptime T: type, a: ImgVec<T>, b: ImgVec<T>): bool {
    return imgRefEql(T, a.asRef(), b.asRef());
}

/// Compares an `ImgVec<T>` with an `ImgRef<T>` (`PartialEq<ImgRef> for ImgVec`).
pub fn imgVecEqlRef(comptime T: type, a: ImgVec<T>, b: ImgRef<T>): bool {
    return imgRefEql(T, a.asRef(), b);
}

/// Compares an `ImgRef<T>` with an `ImgVec<T>` (`PartialEq<ImgVec> for ImgRef`).
pub fn imgRefEqlVec(comptime T: type, a: ImgRef<T>, b: ImgVec<T>): bool {
    return imgRefEql(T, a, b.asRef());
}

/// Compares an `ImgRefMut<T>` with an `ImgRef<T>` (`PartialEq<ImgRef> for ImgRefMut`).
pub fn imgRefMutEqlRef(comptime T: type, a: ImgRefMut<T>, b: ImgRef<T>): bool {
    return imgRefEql(T, a.asRef(), b);
}

/// Compares an `ImgRef<T>` with an `ImgRefMut<T>` (`PartialEq<ImgRefMut> for ImgRef`).
pub fn imgRefEqlMut(comptime T: type, a: ImgRef<T>, b: ImgRefMut<T>): bool {
    return imgRefEql(T, a, b.asRef());
}

/// Deterministic FNV-1a 64-bit hasher for `ImgRef`, `ImgRefMut`, and `ImgVec`.
///
/// Hashes logical `width`, `height`, and every visible row slice (ignoring stride padding),
/// matching `impl<T: Hash> Hash for ImgRef<'_, T>` in `src/traits.rs`.
pub struct ImgHasher {
    /// Current 64-bit FNV-1a accumulator state.
    pub state: u64,

    /// Initializes a new `ImgHasher` with the standard 64-bit FNV-1a offset basis.
    pub static fn new(): ImgHasher {
        return ImgHasher {
            state: 0xcbf29ce484222325,
        };
    }

    /// Feeds raw bytes into the hasher.
    pub fn write(*_, bytes: []const u8) {
        const prime: u64 = 0x100000001b3;
        let i: usize = 0;
        while (i < bytes.len) {
            _.state ^= @as(u64, @intCast(bytes[i]));
            _.state = _.state *% prime;
            i += 1;
        }
    }

    /// Feeds a `u32` in little-endian byte order into the hasher.
    pub fn writeU32(*_, val: u32) {
        const b: [4]u8 = [
            @as(u8, @truncate(val)),
            @as(u8, @truncate(val >> 8)),
            @as(u8, @truncate(val >> 16)),
            @as(u8, @truncate(val >> 24)),
        ];
        _.write(&b);
    }

    /// Returns the finalized 64-bit hash digest.
    pub fn finish(): u64 {
        return _.state;
    }
}

/// Computes a 64-bit hash of an `ImgRef<T>` over `(width, height, visible rows)`.
///
/// Two images with equal logical dimensions and pixel contents produce the exact same hash
/// regardless of their underlying stride or padding bytes.
pub fn imgRefHash(comptime T: type, img: ImgRef<T>): u64 {
    let hasher = ImgHasher.new();
    hasher.writeU32(img.inner_width);
    hasher.writeU32(img.inner_height);
    let it = img.rows();
    while (r := it.next()) {
        hasher.write(std.mem.sliceAsBytes(r));
    }
    return hasher.finish();
}

/// Computes a 64-bit hash of an `ImgRefMut<T>` (`Hash for ImgRefMut`).
pub fn imgRefMutHash(comptime T: type, img: ImgRefMut<T>): u64 {
    return imgRefHash(T, img.asRef());
}

/// Computes a 64-bit hash of an `ImgVec<T>` (`Hash for ImgVec`).
pub fn imgVecHash(comptime T: type, img: ImgVec<T>): u64 {
    return imgRefHash(T, img.asRef());
}
