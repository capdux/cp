// imgref/src/iter.cp — Row and pixel iterators for ImgRef, ImgRefMut, and ImgVec.
// Ported 1:1 from crates.io/imgref@1.12.3 `src/iter.rs`.

/// Bounds on the remaining length of an iterator, mirroring Rust's `(usize, Option<usize>)`.
pub struct SizeHint {
    /// Lower bound on remaining elements.
    pub lower: usize,
    /// Optional upper bound on remaining elements.
    pub upper: usize?,
}

/// Rows of the image. Call `img.rows()` to create it.
///
/// Each element is a slice `row_width` pixels wide. Ignores padding, if there's any.
/// Implements forward, backward (`nextBack`), random-skip (`nth`), exact-size (`len`),
/// and fused iteration semantics.
pub struct RowsIter<T> {
    /// Valid slice backing all rows (length is guaranteed sufficient for all rows).
    pub data: []const T,
    /// Logical width of each yielded row slice in pixels.
    pub row_width: usize,
    /// Number of pixels between the start of consecutive rows (`>= row_width`, `> 0`).
    pub row_stride: usize,
    /// Index of the next row to yield from the front.
    pub front_row: usize,
    /// Exclusive index of the next row to yield from the back.
    pub back_row: usize,

    /// Creates a `RowsIter<T>` from a pre-validated slice, logical width, height, and stride.
    pub static fn init(valid_data: []const T, w: usize, h: usize, s: usize): RowsIter<T> {
        return RowsIter<T> {
            data: valid_data,
            row_width: w,
            row_stride: s,
            front_row: 0,
            back_row: h,
        };
    }

    /// Returns the number of remaining rows in the iterator (`ExactSizeIterator::len`).
    pub fn len(): usize {
        if (_.back_row <= _.front_row) {
            return 0;
        }
        return _.back_row - _.front_row;
    }

    /// Returns `true` if no rows remain.
    pub fn isEmpty(): bool {
        return _.front_row >= _.back_row;
    }

    /// Returns exact lower and upper bounds on remaining rows (`Iterator::size_hint`).
    pub fn sizeHint(): SizeHint {
        const rem = _.len();
        return SizeHint {
            lower: rem,
            upper: rem,
        };
    }

    /// Advances the iterator from the front and returns the next row slice of length `row_width`.
    pub fn next(*_): ([]const T)? {
        if (_.front_row >= _.back_row) {
            return null;
        }
        const start = _.front_row * _.row_stride;
        const end = start + _.row_width;
        _.front_row += 1;
        return _.data[start..end];
    }

    /// Advances the iterator from the back and returns the last remaining row slice
    /// (`DoubleEndedIterator::next_back`).
    pub fn nextBack(*_): ([]const T)? {
        if (_.front_row >= _.back_row) {
            return null;
        }
        _.back_row -= 1;
        const start = _.back_row * _.row_stride;
        const end = start + _.row_width;
        return _.data[start..end];
    }

    /// Returns the `n`-th remaining row slice (0-based), advancing past skipped rows
    /// (`Iterator::nth`).
    pub fn nth(*_, n: usize): ([]const T)? {
        const rem = _.len();
        if (n >= rem) {
            _.front_row = _.back_row;
            return null;
        }
        _.front_row += n;
        return _.next();
    }

    /// Returns the `n`-th remaining row from the back (0-based), advancing the back cursor
    /// (`DoubleEndedIterator::nth_back`).
    pub fn nthBack(*_, n: usize): ([]const T)? {
        const rem = _.len();
        if (n >= rem) {
            _.back_row = _.front_row;
            return null;
        }
        _.back_row -= n;
        return _.nextBack();
    }

    /// Consumes the remaining rows and returns their count (`Iterator::count`).
    pub fn count(*_): usize {
        const rem = _.len();
        _.front_row = _.back_row;
        return rem;
    }
}

/// Mutable rows of the image. Call `img.rowsMut()` to create it.
///
/// Each element is a mutable slice `row_width` pixels wide. Ignores padding, if there's any.
pub struct RowsIterMut<T> {
    /// Valid mutable slice backing all rows.
    pub data: []T,
    /// Logical width of each yielded row slice in pixels.
    pub row_width: usize,
    /// Number of pixels between the start of consecutive rows (`>= row_width`, `> 0`).
    pub row_stride: usize,
    /// Index of the next row to yield from the front.
    pub front_row: usize,
    /// Exclusive index of the next row to yield from the back.
    pub back_row: usize,

    /// Creates a `RowsIterMut<T>` from a pre-validated mutable slice, width, height, and stride.
    pub static fn init(valid_data: []T, w: usize, h: usize, s: usize): RowsIterMut<T> {
        return RowsIterMut<T> {
            data: valid_data,
            row_width: w,
            row_stride: s,
            front_row: 0,
            back_row: h,
        };
    }

    /// Returns the number of remaining mutable rows (`ExactSizeIterator::len`).
    pub fn len(): usize {
        if (_.back_row <= _.front_row) {
            return 0;
        }
        return _.back_row - _.front_row;
    }

    /// Returns `true` if no rows remain.
    pub fn isEmpty(): bool {
        return _.front_row >= _.back_row;
    }

    /// Returns exact lower and upper bounds on remaining rows (`Iterator::size_hint`).
    pub fn sizeHint(): SizeHint {
        const rem = _.len();
        return SizeHint {
            lower: rem,
            upper: rem,
        };
    }

    /// Advances the iterator from the front and returns the next mutable row slice.
    pub fn next(*_): ([]T)? {
        if (_.front_row >= _.back_row) {
            return null;
        }
        const start = _.front_row * _.row_stride;
        const end = start + _.row_width;
        _.front_row += 1;
        return _.data[start..end];
    }

    /// Advances the iterator from the back and returns the last remaining mutable row slice
    /// (`DoubleEndedIterator::next_back`).
    pub fn nextBack(*_): ([]T)? {
        if (_.front_row >= _.back_row) {
            return null;
        }
        _.back_row -= 1;
        const start = _.back_row * _.row_stride;
        const end = start + _.row_width;
        return _.data[start..end];
    }

    /// Returns the `n`-th remaining mutable row slice (0-based), advancing past skipped rows.
    pub fn nth(*_, n: usize): ([]T)? {
        const rem = _.len();
        if (n >= rem) {
            _.front_row = _.back_row;
            return null;
        }
        _.front_row += n;
        return _.next();
    }

    /// Returns the `n`-th remaining mutable row slice from the back (0-based).
    pub fn nthBack(*_, n: usize): ([]T)? {
        const rem = _.len();
        if (n >= rem) {
            _.back_row = _.front_row;
            return null;
        }
        _.back_row -= n;
        return _.nextBack();
    }

    /// Consumes the remaining rows and returns their count (`Iterator::count`).
    pub fn count(*_): usize {
        const rem = _.len();
        _.front_row = _.back_row;
        return rem;
    }
}

/// Iterator over the entire underlying buffer in chunks of `stride` pixels, including padding.
///
/// Mirrors `ImgExt::rows_padded` (`slice::Chunks<'_, Pixel>`).
/// Rows have up to `chunk_stride` width; the final row may be shorter.
pub struct RowsPaddedIter<T> {
    /// Full underlying pixel buffer.
    pub data: []const T,
    /// Stride chunk size (`> 0`).
    pub chunk_stride: usize,
    /// Current byte/element offset in `data`.
    pub pos: usize,

    /// Creates a `RowsPaddedIter<T>` over `buf_data` with chunk size `s`.
    pub static fn init(buf_data: []const T, s: usize): RowsPaddedIter<T> {
        if (s == 0) {
            @panic("Invalid ImgRef params: stride cannot be 0");
        }
        return RowsPaddedIter<T> {
            data: buf_data,
            chunk_stride: s,
            pos: 0,
        };
    }

    /// Returns the number of remaining padded chunks.
    pub fn len(): usize {
        if (_.pos >= _.data.len) {
            return 0;
        }
        const rem = _.data.len - _.pos;
        return (rem + _.chunk_stride - 1) / _.chunk_stride;
    }

    /// Returns exact lower and upper bounds on remaining padded chunks.
    pub fn sizeHint(): SizeHint {
        const rem = _.len();
        return SizeHint {
            lower: rem,
            upper: rem,
        };
    }

    /// Yields the next chunk of up to `chunk_stride` pixels.
    pub fn next(*_): ([]const T)? {
        if (_.pos >= _.data.len) {
            return null;
        }
        const start = _.pos;
        const end = if (start + _.chunk_stride <= _.data.len) start + _.chunk_stride else _.data.len;
        _.pos = end;
        return _.data[start..end];
    }

    /// Consumes remaining chunks and returns their count.
    pub fn count(*_): usize {
        const rem = _.len();
        _.pos = _.data.len;
        return rem;
    }
}

/// Mutable iterator over the entire underlying buffer in chunks of `stride` pixels, including padding.
///
/// Mirrors `ImgExtMut::rows_padded_mut` (`slice::ChunksMut<'_, Pixel>`).
pub struct RowsPaddedIterMut<T> {
    /// Full underlying mutable pixel buffer.
    pub data: []T,
    /// Stride chunk size (`> 0`).
    pub chunk_stride: usize,
    /// Current element offset in `data`.
    pub pos: usize,

    /// Creates a `RowsPaddedIterMut<T>` over `buf_data` with chunk size `s`.
    pub static fn init(buf_data: []T, s: usize): RowsPaddedIterMut<T> {
        if (s == 0) {
            @panic("Invalid ImgRef params: stride cannot be 0");
        }
        return RowsPaddedIterMut<T> {
            data: buf_data,
            chunk_stride: s,
            pos: 0,
        };
    }

    /// Returns the number of remaining padded chunks.
    pub fn len(): usize {
        if (_.pos >= _.data.len) {
            return 0;
        }
        const rem = _.data.len - _.pos;
        return (rem + _.chunk_stride - 1) / _.chunk_stride;
    }

    /// Returns exact lower and upper bounds on remaining padded chunks.
    pub fn sizeHint(): SizeHint {
        const rem = _.len();
        return SizeHint {
            lower: rem,
            upper: rem,
        };
    }

    /// Yields the next mutable chunk of up to `chunk_stride` pixels.
    pub fn next(*_): ([]T)? {
        if (_.pos >= _.data.len) {
            return null;
        }
        const start = _.pos;
        const end = if (start + _.chunk_stride <= _.data.len) start + _.chunk_stride else _.data.len;
        _.pos = end;
        return _.data[start..end];
    }

    /// Consumes remaining chunks and returns their count.
    pub fn count(*_): usize {
        const rem = _.len();
        _.pos = _.data.len;
        return rem;
    }
}

/// Iterates over pixels in the (sub)image by immutable pointer (`*const T`), ignoring padding.
///
/// Call `img.pixelsRef()` to create it.
pub struct PixelsRefIter<T> {
    /// Validated backing slice of pixels.
    pub data: []const T,
    /// Current pixel index within `data`.
    pub current: usize,
    /// End index of the current row within `data`.
    pub current_line_end: usize,
    /// Number of full rows remaining after the current row.
    pub rows_left: usize,
    /// Non-zero width of each row (set to 1 when image is empty).
    pub row_width: usize,
    /// Number of padding pixels between the end of one row and the start of the next.
    pub pad: usize,

    /// Creates a `PixelsRefIter<T>` from a pre-validated slice, width, height, and stride.
    pub static fn init(valid_data: []const T, w: usize, h: usize, s: usize): PixelsRefIter<T> {
        if (w > 0 && h > 0) {
            return PixelsRefIter<T> {
                data: valid_data,
                current: 0,
                current_line_end: w,
                rows_left: h - 1,
                row_width: w,
                pad: s - w,
            };
        }
        return PixelsRefIter<T> {
            data: valid_data,
            current: 0,
            current_line_end: 0,
            rows_left: 0,
            row_width: 1,
            pad: 0,
        };
    }

    /// Advances the iterator and returns a const pointer to the next pixel, or `null` when done.
    pub fn next(*_): (*const T)? {
        if (_.current >= _.current_line_end) {
            if (_.rows_left == 0) {
                return null;
            }
            _.rows_left -= 1;
            _.current = _.current_line_end + _.pad;
            _.current_line_end = _.current + _.row_width;
        }
        const px: *const T = &_.data[_.current];
        _.current += 1;
        return px;
    }

    /// Returns the exact number of pixels remaining (`ExactSizeIterator::len`).
    pub fn len(): usize {
        const this_line = if (_.current_line_end >= _.current) _.current_line_end - _.current else 0;
        return this_line + _.rows_left * _.row_width;
    }

    /// Returns `true` if no pixels remain.
    pub fn isEmpty(): bool {
        return _.len() == 0;
    }

    /// Returns exact lower and upper bounds on remaining pixels (`Iterator::size_hint`).
    pub fn sizeHint(): SizeHint {
        const rem = _.len();
        return SizeHint {
            lower: rem,
            upper: rem,
        };
    }

    /// Consumes all remaining pixels and returns their count (`Iterator::count`).
    pub fn count(*_): usize {
        const rem = _.len();
        _.current = _.current_line_end;
        _.rows_left = 0;
        return rem;
    }
}

/// Iterates over pixels in the (sub)image by value, ignoring padding.
///
/// Call `img.pixels()` to create it.
pub struct PixelsIter<T> {
    /// Underlying reference pixel iterator.
    pub inner: PixelsRefIter<T>,

    /// Creates a `PixelsIter<T>` from a pre-validated slice, width, height, and stride.
    pub static fn init(valid_data: []const T, w: usize, h: usize, s: usize): PixelsIter<T> {
        return PixelsIter<T> {
            inner: PixelsRefIter<T>.init(valid_data, w, h, s),
        };
    }

    /// Advances the iterator and returns the next pixel value, or `null` when done.
    pub fn next(*_): T? {
        if (p := _.inner.next()) {
            return p.*;
        }
        return null;
    }

    /// Returns the exact number of pixels remaining (`ExactSizeIterator::len`).
    pub fn len(): usize {
        return _.inner.len();
    }

    /// Returns `true` if no pixels remain.
    pub fn isEmpty(): bool {
        return _.inner.isEmpty();
    }

    /// Returns exact lower and upper bounds on remaining pixels (`Iterator::size_hint`).
    pub fn sizeHint(): SizeHint {
        return _.inner.sizeHint();
    }

    /// Consumes all remaining pixels and returns their count (`Iterator::count`).
    pub fn count(*_): usize {
        return _.inner.count();
    }
}

/// Iterates over pixels in the (sub)image by mutable pointer (`*T`), ignoring padding.
///
/// Call `img.pixelsMut()` to create it.
pub struct PixelsIterMut<T> {
    /// Validated mutable backing slice of pixels.
    pub data: []T,
    /// Current pixel index within `data`.
    pub current: usize,
    /// End index of the current row within `data`.
    pub current_line_end: usize,
    /// Number of full rows remaining after the current row.
    pub rows_left: usize,
    /// Non-zero width of each row (set to 1 when image is empty).
    pub row_width: usize,
    /// Number of padding pixels between the end of one row and the start of the next.
    pub pad: usize,

    /// Creates a `PixelsIterMut<T>` from a pre-validated mutable slice, width, height, and stride.
    pub static fn init(valid_data: []T, w: usize, h: usize, s: usize): PixelsIterMut<T> {
        if (w > 0 && h > 0) {
            return PixelsIterMut<T> {
                data: valid_data,
                current: 0,
                current_line_end: w,
                rows_left: h - 1,
                row_width: w,
                pad: s - w,
            };
        }
        return PixelsIterMut<T> {
            data: valid_data,
            current: 0,
            current_line_end: 0,
            rows_left: 0,
            row_width: 1,
            pad: 0,
        };
    }

    /// Advances the iterator and returns a mutable pointer to the next pixel, or `null` when done.
    pub fn next(*_): (*T)? {
        if (_.current >= _.current_line_end) {
            if (_.rows_left == 0) {
                return null;
            }
            _.rows_left -= 1;
            _.current = _.current_line_end + _.pad;
            _.current_line_end = _.current + _.row_width;
        }
        const px: *T = &_.data[_.current];
        _.current += 1;
        return px;
    }

    /// Returns the exact number of pixels remaining (`ExactSizeIterator::len`).
    pub fn len(): usize {
        const this_line = if (_.current_line_end >= _.current) _.current_line_end - _.current else 0;
        return this_line + _.rows_left * _.row_width;
    }

    /// Returns `true` if no pixels remain.
    pub fn isEmpty(): bool {
        return _.len() == 0;
    }

    /// Returns exact lower and upper bounds on remaining pixels (`Iterator::size_hint`).
    pub fn sizeHint(): SizeHint {
        const rem = _.len();
        return SizeHint {
            lower: rem,
            upper: rem,
        };
    }

    /// Consumes all remaining pixels and returns their count (`Iterator::count`).
    pub fn count(*_): usize {
        const rem = _.len();
        _.current = _.current_line_end;
        _.rows_left = 0;
        return rem;
    }
}
