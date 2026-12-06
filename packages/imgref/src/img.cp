// imgref/src/img.cp — Core 2D image container types: Img<Container>, ImgRef<T>, ImgRefMut<T>, ImgVec<T>, ImgCow<T>.
// Ported 1:1 from crates.io/imgref@1.12.3 `src/lib.rs`.

import {
    RowsIter,
    RowsIterMut,
    RowsPaddedIter,
    RowsPaddedIterMut,
    PixelsIter,
    PixelsRefIter,
    PixelsIterMut,
} from "./iter.cp";

/// Maximum representable width or height (`u32::MAX`).
pub const MAX_DIMENSION: usize = 4294967295;

/// Result of slicing a sub-image window: `(start, end, stride)`.
pub struct SubImageBounds {
    /// Inclusive start index into the parent buffer.
    pub start: usize,
    /// Exclusive end index into the parent buffer.
    pub end: usize,
    /// Preserved row stride of the sub-image.
    pub stride: usize,
}

/// Panic helper invoked when image dimensions, stride, or buffer length are invalid.
///
/// Mirrors `imgref_invalid_size` in Rust's `imgref`.
pub fn imgrefInvalidSize(w: u32, h: u32, s: usize, min_size: usize, buf_len: usize): noreturn {
    * = w;
    * = h;
    * = s;
    * = min_size;
    * = buf_len;
    @panic("Invalid ImgRef params");
}

/// Computes the minimum required buffer length for an image with `(w, h, s)` using
/// checked arithmetic to prevent overflow, panicking if `buf_len` is insufficient.
///
/// Mirrors `Img::valid_min_len` in Rust's `imgref`.
pub fn computeValidMinLen(w: usize, h: usize, s: usize, buf_len: usize): usize {
    if (s == 0 || s < w) {
        imgrefInvalidSize(@as(u32, @truncate(w)), @as(u32, @truncate(h)), s, 0, buf_len);
    }
    let min_size: usize = 0;
    if (h > 0 && w > 0) {
        const mul_res = @mulWithOverflow(s, h - 1);
        if (mul_res[1] != 0) {
            imgrefInvalidSize(@as(u32, @truncate(w)), @as(u32, @truncate(h)), s, std.math.maxInt(usize), buf_len);
        }
        const add_res = @addWithOverflow(mul_res[0], w);
        if (add_res[1] != 0) {
            imgrefInvalidSize(@as(u32, @truncate(w)), @as(u32, @truncate(h)), s, std.math.maxInt(usize), buf_len);
        }
        min_size = add_res[0];
    }
    if (buf_len < min_size) {
        imgrefInvalidSize(@as(u32, @truncate(w)), @as(u32, @truncate(h)), s, min_size, buf_len);
    }
    return min_size;
}

/// Computes `(start, end, stride)` bounds for a sub-image at `(left, top)` of size `(w, h)`.
///
/// When `left > 0` and `h` reaches the bottom of the parent buffer, the final row may be
/// shorter than `s`, so `end` shrinks to `full_strides_end + w - s` when necessary.
pub fn computeSubImageBounds(
    left: usize,
    top: usize,
    w: usize,
    h: usize,
    s: usize,
    buf_len: usize,
): SubImageBounds {
    const start = s * top + left;
    const full_strides_end = start + s * h;
    let end: usize = full_strides_end;
    if (buf_len < full_strides_end) {
        if (h == 0) {
            @panic("Invalid ImgRef params: sub-image height is 0 with out-of-bounds buffer");
        }
        const min_strides_len = full_strides_end + w - s;
        if (buf_len < min_strides_len) {
            @panic("the buffer is too small to fit the subimage");
        }
        end = min_strides_len;
    }
    return SubImageBounds {
        start: start,
        end: end,
        stride: s,
    };
}

/// Copy-on-write pixel buffer returned by `toContiguousBuf()` and stored by `ImgCow<T>`.
///
/// Mirrors `alloc::borrow::Cow<'a, [T]>` in Rust's `imgref`.
pub struct CowBuf<T> {
    /// Borrowed slice when `is_owned == false`.
    pub borrowed: []const T,
    /// Owned heap-allocated buffer when `is_owned == true`.
    pub owned: std.ArrayList(T),
    /// Allocator used when `is_owned == true`.
    pub allocator: std.mem.Allocator?,
    /// Discriminator: `true` if `owned` holds the data, `false` if `borrowed` holds it.
    pub is_owned: bool,

    /// Creates a borrowed `CowBuf<T>` without allocating.
    pub static fn fromBorrowed(slice: []const T): CowBuf<T> {
        return CowBuf<T> {
            borrowed: slice,
            owned: .empty,
            allocator: null,
            is_owned: false,
        };
    }

    /// Creates an owned `CowBuf<T>` taking ownership of `list`.
    pub static fn fromOwned(allocator: std.mem.Allocator, list: std.ArrayList(T)): CowBuf<T> {
        return CowBuf<T> {
            borrowed: list.items[0..0],
            owned: list,
            allocator: allocator,
            is_owned: true,
        };
    }

    /// Releases owned memory if this `CowBuf` is owned; no-op when borrowed.
    pub fn deinit(*_) {
        if (_.is_owned) {
            if (alloc := _.allocator) {
                _.owned.deinit(alloc);
            }
            _.is_owned = false;
        }
    }

    /// Returns a read-only slice view of the underlying pixels.
    pub fn asSlice(): []const T {
        if (_.is_owned) {
            return _.owned.items;
        }
        return _.borrowed;
    }

    /// Returns the number of pixels in the buffer.
    pub fn len(): usize {
        return _.asSlice().len;
    }

    /// Converts this `CowBuf<T>` into an owned `std.ArrayList(T)` using `alloc`,
    /// cloning borrowed pixels if necessary.
    pub fn intoOwned(*_, alloc: std.mem.Allocator): std.ArrayList(T) {
        if (_.is_owned) {
            const out = _.owned;
            _.owned = .empty;
            _.is_owned = false;
            return out;
        }
        let list: std.ArrayList(T) = .empty;
        list.appendSlice(alloc, _.borrowed) catch @panic("imgref out of memory");
        return list;
    }
}

/// Contiguous pixel buffer paired with logical `(width, height)` dimensions.
///
/// Returned by `ImgRef::toContiguousBuf`, `ImgVec::asContiguousBuf`, and `ImgVec::intoContiguousBuf`.
pub struct ContiguousBuf<T> {
    /// Contiguous pixel data of length `img_width * img_height`.
    pub buf: CowBuf<T>,
    /// Image width in pixels.
    pub img_width: usize,
    /// Image height in pixels.
    pub img_height: usize,

    /// Releases owned buffer memory if applicable.
    pub fn deinit(*_) {
        _.buf.deinit();
    }

    /// Returns the contiguous pixel slice.
    pub fn asSlice(): []const T {
        return _.buf.asSlice();
    }
}

/// Contiguous owned vector paired with logical `(width, height)` dimensions.
///
/// Returned by `ImgVec::intoContiguousBuf`.
pub struct OwnedContiguousBuf<T> {
    /// Owned contiguous pixel buffer (`len == img_width * img_height`).
    pub buf: std.ArrayList(T),
    /// Allocator owning `buf`.
    pub allocator: std.mem.Allocator,
    /// Image width in pixels.
    pub img_width: usize,
    /// Image height in pixels.
    pub img_height: usize,

    /// Releases the owned pixel buffer.
    pub fn deinit(*_) {
        _.buf.deinit(_.allocator);
    }

    /// Returns a read-only slice of the contiguous pixels.
    pub fn asSlice(): []const T {
        return _.buf.items;
    }
}

/// Generic 2D image container wrapping any user-defined `Container` type.
///
/// Mirrors `pub struct Img<Container>` in Rust's `imgref`.
/// For slice and owned vector images with full iteration/indexing/sub-image methods,
/// use `ImgRef<T>`, `ImgRefMut<T>`, and `ImgVec<T>`.
pub struct Img<Container> {
    /// Underlying pixel storage container.
    pub inner_buf: Container,
    /// Number of pixels to skip to advance to the next row (`>= img_width`, `> 0`).
    pub inner_stride: usize,
    /// Logical width of the image in pixels.
    pub inner_width: u32,
    /// Logical height of the image in pixels.
    pub inner_height: u32,

    /// Creates a new `Img<Container>` with explicit `s` (stride).
    ///
    /// Panics if `s == 0`, `s < w`, `w > u32::MAX`, or `h > u32::MAX`.
    pub static fn newStride(storage: Container, w: usize, h: usize, s: usize): Img<Container> {
        if (s == 0 || s < w || w > MAX_DIMENSION || h > MAX_DIMENSION) {
            imgrefInvalidSize(@as(u32, @truncate(w)), @as(u32, @truncate(h)), s, 0, 0);
        }
        return Img<Container> {
            inner_buf: storage,
            inner_stride: s,
            inner_width: @as(u32, @intCast(w)),
            inner_height: @as(u32, @intCast(h)),
        };
    }

    /// Creates a new contiguous `Img<Container>` where `stride == w`.
    pub static fn new(storage: Container, w: usize, h: usize): Img<Container> {
        return Img<Container>.newStride(storage, w, h, w);
    }

    /// Width of the image in pixels.
    pub fn width(): usize {
        return @as(usize, @intCast(_.inner_width));
    }

    /// Height of the image in pixels.
    pub fn height(): usize {
        return @as(usize, @intCast(_.inner_height));
    }

    /// Number of pixels to skip in the container to advance to the next row.
    pub fn stride(): usize {
        return _.inner_stride;
    }

    /// Immutable pointer to the underlying container.
    pub fn buf(*_): *const Container {
        return &_.inner_buf;
    }

    /// Mutable pointer to the underlying container.
    pub fn bufMut(*_): *Container {
        return &_.inner_buf;
    }

    /// Consumes the image and returns the underlying container.
    pub fn intoBuf(): Container {
        return _.inner_buf;
    }

    /// Validates that `buf_len` is large enough for `(width, height, stride)`.
    pub fn validMinLen(buf_len: usize): usize {
        return computeValidMinLen(_.width(), _.height(), _.stride(), buf_len);
    }
}

/// Immutable reference to 2D pixels inside a buffer (`Img<&'slice [Pixel]>`).
///
/// Pass this structure by value. Only `width` pixels of every `stride` are part of the image.
pub struct ImgRef<T> {
    /// Backing read-only pixel slice.
    pub inner_buf: []const T,
    /// Number of pixels to skip between consecutive rows (`>= inner_width`, `> 0`).
    pub inner_stride: usize,
    /// Width of the image in pixels.
    pub inner_width: u32,
    /// Height of the image in pixels.
    pub inner_height: u32,

    /// Creates a new `ImgRef<T>` with explicit stride `s`.
    ///
    /// Panics if `s == 0`, `s < w`, `w > u32::MAX`, or `h > u32::MAX`.
    pub static fn newStride(slice: []const T, w: usize, h: usize, s: usize): ImgRef<T> {
        if (s == 0 || s < w || w > MAX_DIMENSION || h > MAX_DIMENSION) {
            imgrefInvalidSize(@as(u32, @truncate(w)), @as(u32, @truncate(h)), s, 0, slice.len);
        }
        return ImgRef<T> {
            inner_buf: slice,
            inner_stride: s,
            inner_width: @as(u32, @intCast(w)),
            inner_height: @as(u32, @intCast(h)),
        };
    }

    /// Creates a new contiguous `ImgRef<T>` where `stride == w`.
    pub static fn new(slice: []const T, w: usize, h: usize): ImgRef<T> {
        return ImgRef<T>.newStride(slice, w, h, w);
    }

    /// Width of the image in pixels.
    pub fn width(): usize {
        return @as(usize, @intCast(_.inner_width));
    }

    /// Height of the image in pixels.
    pub fn height(): usize {
        return @as(usize, @intCast(_.inner_height));
    }

    /// Number of pixels between the start of consecutive rows.
    pub fn stride(): usize {
        return _.inner_stride;
    }

    /// Maximum possible width of the data including stride padding (`ImgExt::width_padded`).
    pub fn widthPadded(): usize {
        return _.inner_stride;
    }

    /// Height in number of full strides (`ImgExt::height_padded`).
    ///
    /// Panics if `buf().len` is not an exact multiple of `stride()`.
    pub fn heightPadded(): usize {
        const total = _.inner_buf.len;
        if (total % _.inner_stride != 0) {
            @panic("Invalid ImgRef params: buffer length is not a multiple of stride");
        }
        return total / _.inner_stride;
    }

    /// Returns the underlying pixel slice (including padding).
    pub fn buf(): []const T {
        return _.inner_buf;
    }

    /// Consumes the view and returns the underlying pixel slice.
    pub fn intoBuf(): []const T {
        return _.inner_buf;
    }

    /// Returns a copy of this `ImgRef<T>` (`ImgExt::as_ref`).
    pub fn asRef(): ImgRef<T> {
        return ImgRef<T> {
            inner_buf: _.inner_buf,
            inner_stride: _.inner_stride,
            inner_width: _.inner_width,
            inner_height: _.inner_height,
        };
    }

    /// Returns the prefix of `buf()` validated to cover all `height` rows.
    pub fn validBuf(): []const T {
        const min_len = computeValidMinLen(_.width(), _.height(), _.inner_stride, _.inner_buf.len);
        return _.inner_buf[0..min_len];
    }

    /// Creates a zero-copy reference to a rectangular sub-region `(left, top, w, h)`.
    ///
    /// Panics if the sub-region extends outside `(width(), height())`.
    pub fn subImage(left: usize, top: usize, w: usize, h: usize): ImgRef<T> {
        if (top + h > _.height() || left + w > _.width()) {
            @panic("sub_image out of bounds");
        }
        const bounds = computeSubImageBounds(left, top, w, h, _.inner_stride, _.inner_buf.len);
        return ImgRef<T>.newStride(_.inner_buf[bounds.start..bounds.end], w, h, bounds.stride);
    }

    /// Iterates over whole rows of pixels as slices of length `width()`.
    pub fn rows(): RowsIter<T> {
        return RowsIter<T>.init(_.validBuf(), _.width(), _.height(), _.inner_stride);
    }

    /// Iterates over the entire buffer in chunks of `stride()` pixels, including padding.
    pub fn rowsPadded(): RowsPaddedIter<T> {
        return RowsPaddedIter<T>.init(_.inner_buf, _.inner_stride);
    }

    /// Iterates over all `width() * height()` pixels by value, ignoring padding.
    pub fn pixels(): PixelsIter<T> {
        return PixelsIter<T>.init(_.validBuf(), _.width(), _.height(), _.inner_stride);
    }

    /// Iterates over all `width() * height()` pixels by immutable pointer, ignoring padding.
    pub fn pixelsRef(): PixelsRefIter<T> {
        return PixelsRefIter<T>.init(_.validBuf(), _.width(), _.height(), _.inner_stride);
    }

    /// Reads the pixel at `(x, y)` (may index into stride padding if `x < stride()`).
    pub fn getPixel(x: usize, y: usize): T {
        if (x >= _.inner_stride) {
            @panic("x coordinate exceeds stride");
        }
        return _.inner_buf[y * _.inner_stride + x];
    }

    /// Reads the pixel at `(x, y)` using `u32` coordinates.
    pub fn getPixelU32(x: u32, y: u32): T {
        if (_.inner_stride > MAX_DIMENSION) {
            @panic("stride exceeds u32 range");
        }
        return _.getPixel(@as(usize, @intCast(x)), @as(usize, @intCast(y)));
    }

    /// Returns the `row_idx`-th row as a slice of length `width()`.
    pub fn row(row_idx: usize): []const T {
        const w = _.width();
        const start = row_idx * _.inner_stride;
        if (start + w > _.inner_buf.len) {
            @panic("row is out of range");
        }
        return _.inner_buf[start..(start + w)];
    }

    /// Returns a contiguous buffer `(CowBuf<T>, width, height)` of length `width * height`.
    ///
    /// Borrows zero-copy when `width == stride`; allocates and copies rows otherwise.
    pub fn toContiguousBuf(allocator: std.mem.Allocator): ContiguousBuf<T> {
        const w = _.width();
        const h = _.height();
        if (w == _.inner_stride) {
            return ContiguousBuf<T> {
                buf: CowBuf<T>.fromBorrowed(_.inner_buf),
                img_width: w,
                img_height: h,
            };
        }
        let list: std.ArrayList(T) = .empty;
        list.ensureTotalCapacity(allocator, w * h) catch @panic("imgref out of memory");
        let it = _.rows();
        while (r := it.next()) {
            list.appendSlice(allocator, r) catch @panic("imgref out of memory");
        }
        return ContiguousBuf<T> {
            buf: CowBuf<T>.fromOwned(allocator, list),
            img_width: w,
            img_height: h,
        };
    }

    /// Creates an `ImgRef<T>` with the same dimensions and stride backed by `replacement_buf`.
    ///
    /// Panics if `replacement_buf.len != _.inner_buf.len`.
    pub fn newBuf(replacement_buf: []const T): ImgRef<T> {
        if (_.inner_buf.len != replacement_buf.len) {
            @panic("new_buf length mismatch");
        }
        return ImgRef<T>.newStride(replacement_buf, _.width(), _.height(), _.inner_stride);
    }

    /// Clones the underlying pixel buffer into an owned `ImgVec<T>` preserving stride.
    pub fn toOwned(allocator: std.mem.Allocator): ImgVec<T> {
        let list: std.ArrayList(T) = .empty;
        list.appendSlice(allocator, _.inner_buf) catch @panic("imgref out of memory");
        return ImgVec<T>.newStride(allocator, list, _.width(), _.height(), _.inner_stride);
    }

    /// Converts this `ImgRef<T>` into a borrowed `ImgCow<T>`.
    pub fn toCow(): ImgCow<T> {
        return ImgCow<T>.fromRef(_);
    }
}

/// Mutable reference to 2D pixels inside a buffer (`Img<&'slice mut [Pixel]>`).
///
/// Only `width` pixels of every `stride` should be modified.
pub struct ImgRefMut<T> {
    /// Backing mutable pixel slice.
    pub inner_buf: []T,
    /// Number of pixels to skip between consecutive rows (`>= inner_width`, `> 0`).
    pub inner_stride: usize,
    /// Width of the image in pixels.
    pub inner_width: u32,
    /// Height of the image in pixels.
    pub inner_height: u32,

    /// Creates a new `ImgRefMut<T>` with explicit stride `s`.
    pub static fn newStride(slice: []T, w: usize, h: usize, s: usize): ImgRefMut<T> {
        if (s == 0 || s < w || w > MAX_DIMENSION || h > MAX_DIMENSION) {
            imgrefInvalidSize(@as(u32, @truncate(w)), @as(u32, @truncate(h)), s, 0, slice.len);
        }
        return ImgRefMut<T> {
            inner_buf: slice,
            inner_stride: s,
            inner_width: @as(u32, @intCast(w)),
            inner_height: @as(u32, @intCast(h)),
        };
    }

    /// Creates a new contiguous `ImgRefMut<T>` where `stride == w`.
    pub static fn new(slice: []T, w: usize, h: usize): ImgRefMut<T> {
        return ImgRefMut<T>.newStride(slice, w, h, w);
    }

    /// Width of the image in pixels.
    pub fn width(): usize {
        return @as(usize, @intCast(_.inner_width));
    }

    /// Height of the image in pixels.
    pub fn height(): usize {
        return @as(usize, @intCast(_.inner_height));
    }

    /// Number of pixels between consecutive rows.
    pub fn stride(): usize {
        return _.inner_stride;
    }

    /// Maximum possible width including stride padding (`ImgExt::width_padded`).
    pub fn widthPadded(): usize {
        return _.inner_stride;
    }

    /// Height in number of full strides (`ImgExt::height_padded`).
    pub fn heightPadded(): usize {
        const total = _.inner_buf.len;
        if (total % _.inner_stride != 0) {
            @panic("Invalid ImgRef params: buffer length is not a multiple of stride");
        }
        return total / _.inner_stride;
    }

    /// Immutable view of the underlying pixel slice.
    pub fn buf(): []const T {
        return _.inner_buf;
    }

    /// Mutable view of the underlying pixel slice.
    pub fn bufMut(*_): []T {
        return _.inner_buf;
    }

    /// Consumes the view and returns the underlying mutable slice.
    pub fn intoBuf(): []T {
        return _.inner_buf;
    }

    /// Converts this mutable reference into an immutable `ImgRef<T>`.
    pub fn asRef(): ImgRef<T> {
        return ImgRef<T> {
            inner_buf: _.inner_buf,
            inner_stride: _.inner_stride,
            inner_width: _.inner_width,
            inner_height: _.inner_height,
        };
    }

    /// Reborrows this mutable reference as a new `ImgRefMut<T>`.
    pub fn asMut(*_): ImgRefMut<T> {
        return ImgRefMut<T> {
            inner_buf: _.inner_buf,
            inner_stride: _.inner_stride,
            inner_width: _.inner_width,
            inner_height: _.inner_height,
        };
    }

    /// Returns the prefix of `bufMut()` validated to cover all `height` rows.
    pub fn validBufMut(*_): []T {
        const min_len = computeValidMinLen(_.width(), _.height(), _.inner_stride, _.inner_buf.len);
        return _.inner_buf[0..min_len];
    }

    /// Creates an immutable sub-image view over `(left, top, w, h)`.
    pub fn subImage(left: usize, top: usize, w: usize, h: usize): ImgRef<T> {
        return _.asRef().subImage(left, top, w, h);
    }

    /// Creates a mutable sub-image view over `(left, top, w, h)`.
    pub fn subImageMut(*_, left: usize, top: usize, w: usize, h: usize): ImgRefMut<T> {
        if (top + h > _.height() || left + w > _.width()) {
            @panic("sub_image_mut out of bounds");
        }
        const bounds = computeSubImageBounds(left, top, w, h, _.inner_stride, _.inner_buf.len);
        return ImgRefMut<T>.newStride(_.inner_buf[bounds.start..bounds.end], w, h, bounds.stride);
    }

    /// Consumes this `ImgRefMut<T>` and returns a mutable sub-image view over `(left, top, w, h)`.
    pub fn intoSubImageMut(*_, left: usize, top: usize, w: usize, h: usize): ImgRefMut<T> {
        return _.subImageMut(left, top, w, h);
    }

    /// Iterates over whole rows as immutable slices of length `width()`.
    pub fn rows(): RowsIter<T> {
        return _.asRef().rows();
    }

    /// Iterates over whole rows as mutable slices of length `width()`.
    pub fn rowsMut(*_): RowsIterMut<T> {
        return RowsIterMut<T>.init(_.validBufMut(), _.width(), _.height(), _.inner_stride);
    }

    /// Iterates over the entire buffer in chunks of `stride()`, including padding.
    pub fn rowsPadded(): RowsPaddedIter<T> {
        return RowsPaddedIter<T>.init(_.inner_buf, _.inner_stride);
    }

    /// Iterates over the entire buffer in mutable chunks of `stride()`, including padding.
    pub fn rowsPaddedMut(*_): RowsPaddedIterMut<T> {
        return RowsPaddedIterMut<T>.init(_.inner_buf, _.inner_stride);
    }

    /// Iterates over all pixels by value, ignoring padding.
    pub fn pixels(): PixelsIter<T> {
        return _.asRef().pixels();
    }

    /// Iterates over all pixels by immutable pointer, ignoring padding.
    pub fn pixelsRef(): PixelsRefIter<T> {
        return _.asRef().pixelsRef();
    }

    /// Iterates over all pixels by mutable pointer, ignoring padding.
    pub fn pixelsMut(*_): PixelsIterMut<T> {
        return PixelsIterMut<T>.init(_.validBufMut(), _.width(), _.height(), _.inner_stride);
    }

    /// Reads the pixel at `(x, y)`.
    pub fn getPixel(x: usize, y: usize): T {
        return _.asRef().getPixel(x, y);
    }

    /// Reads the pixel at `(x, y)` using `u32` coordinates.
    pub fn getPixelU32(x: u32, y: u32): T {
        return _.asRef().getPixelU32(x, y);
    }

    /// Returns a mutable pointer to the pixel at `(x, y)`.
    pub fn getPixelMut(*_, x: usize, y: usize): *T {
        if (x >= _.inner_stride) {
            @panic("x coordinate exceeds stride");
        }
        return &_.inner_buf[y * _.inner_stride + x];
    }

    /// Writes `px` to `(x, y)`.
    pub fn setPixel(*_, x: usize, y: usize, px: T) {
        if (x >= _.inner_stride) {
            @panic("x coordinate exceeds stride");
        }
        _.inner_buf[y * _.inner_stride + x] = px;
    }

    /// Writes `px` to `(x, y)` using `u32` coordinates.
    pub fn setPixelU32(*_, x: u32, y: u32, px: T) {
        if (_.inner_stride > MAX_DIMENSION) {
            @panic("stride exceeds u32 range");
        }
        _.setPixel(@as(usize, @intCast(x)), @as(usize, @intCast(y)), px);
    }

    /// Returns the `row_idx`-th row as an immutable slice.
    pub fn row(row_idx: usize): []const T {
        return _.asRef().row(row_idx);
    }

    /// Returns the `row_idx`-th row as a mutable slice.
    pub fn rowMut(*_, row_idx: usize): []T {
        const w = _.width();
        const start = row_idx * _.inner_stride;
        if (start + w > _.inner_buf.len) {
            @panic("row is out of range");
        }
        return _.inner_buf[start..(start + w)];
    }

    /// Creates a new `ImgRefMut<T>` with the same dimensions and stride backed by `replacement_buf`.
    pub fn newBuf(replacement_buf: []T): ImgRefMut<T> {
        if (_.inner_buf.len != replacement_buf.len) {
            @panic("new_buf length mismatch");
        }
        return ImgRefMut<T>.newStride(replacement_buf, _.width(), _.height(), _.inner_stride);
    }
}

/// Owned 2D pixel image (`Img<Vec<Pixel>>`).
///
/// The pixels are oriented top-left first and rows are `stride` pixels wide.
/// Call `deinit()` to free the owned buffer.
pub struct ImgVec<T> {
    /// Owned dynamic pixel buffer.
    pub inner_buf: std.ArrayList(T),
    /// Allocator owning `inner_buf`.
    pub allocator: std.mem.Allocator,
    /// Number of pixels between consecutive rows (`>= inner_width`, `> 0`).
    pub inner_stride: usize,
    /// Width of the image in pixels.
    pub inner_width: u32,
    /// Height of the image in pixels.
    pub inner_height: u32,

    /// Creates a new `ImgVec<T>` taking ownership of `list` with explicit stride `s`.
    pub static fn newStride(
        allocator: std.mem.Allocator,
        list: std.ArrayList(T),
        w: usize,
        h: usize,
        s: usize,
    ): ImgVec<T> {
        if (s == 0 || s < w || w > MAX_DIMENSION || h > MAX_DIMENSION) {
            imgrefInvalidSize(@as(u32, @truncate(w)), @as(u32, @truncate(h)), s, 0, list.items.len);
        }
        return ImgVec<T> {
            inner_buf: list,
            allocator: allocator,
            inner_stride: s,
            inner_width: @as(u32, @intCast(w)),
            inner_height: @as(u32, @intCast(h)),
        };
    }

    /// Creates a new contiguous `ImgVec<T>` where `stride == w`.
    pub static fn new(
        allocator: std.mem.Allocator,
        list: std.ArrayList(T),
        w: usize,
        h: usize,
    ): ImgVec<T> {
        return ImgVec<T>.newStride(allocator, list, w, h, w);
    }

    /// Creates a new `ImgVec<T>` by copying elements from `slice` with explicit stride `s`.
    pub static fn fromSliceStride(
        allocator: std.mem.Allocator,
        slice: []const T,
        w: usize,
        h: usize,
        s: usize,
    ): ImgVec<T> {
        let list: std.ArrayList(T) = .empty;
        list.appendSlice(allocator, slice) catch @panic("imgref out of memory");
        return ImgVec<T>.newStride(allocator, list, w, h, s);
    }

    /// Creates a new contiguous `ImgVec<T>` by copying elements from `slice`.
    pub static fn fromSlice(
        allocator: std.mem.Allocator,
        slice: []const T,
        w: usize,
        h: usize,
    ): ImgVec<T> {
        return ImgVec<T>.fromSliceStride(allocator, slice, w, h, w);
    }

    /// Allocates a new `ImgVec<T>` filled with `fill_val` of size `s * h` (or `1` if empty).
    pub static fn filledStride(
        allocator: std.mem.Allocator,
        fill_val: T,
        w: usize,
        h: usize,
        s: usize,
    ): ImgVec<T> {
        if (s == 0 || s < w || w > MAX_DIMENSION || h > MAX_DIMENSION) {
            imgrefInvalidSize(@as(u32, @truncate(w)), @as(u32, @truncate(h)), s, 0, 0);
        }
        let list: std.ArrayList(T) = .empty;
        const count = s * h;
        list.appendNTimes(allocator, fill_val, count) catch @panic("imgref out of memory");
        return ImgVec<T>.newStride(allocator, list, w, h, s);
    }

    /// Allocates a contiguous `ImgVec<T>` filled with `fill_val` of size `w * h`.
    pub static fn filled(
        allocator: std.mem.Allocator,
        fill_val: T,
        w: usize,
        h: usize,
    ): ImgVec<T> {
        return ImgVec<T>.filledStride(allocator, fill_val, w, h, w);
    }

    /// Releases the owned pixel buffer.
    pub fn deinit(*_) {
        _.inner_buf.deinit(_.allocator);
    }

    /// Deep-clones this `ImgVec<T>` using its allocator.
    pub fn clone(): ImgVec<T> {
        return ImgVec<T>.fromSliceStride(_.allocator, _.inner_buf.items, _.width(), _.height(), _.inner_stride);
    }

    /// Width of the image in pixels.
    pub fn width(): usize {
        return @as(usize, @intCast(_.inner_width));
    }

    /// Height of the image in pixels.
    pub fn height(): usize {
        return @as(usize, @intCast(_.inner_height));
    }

    /// Number of pixels between consecutive rows.
    pub fn stride(): usize {
        return _.inner_stride;
    }

    /// Maximum possible width including stride padding (`ImgExt::width_padded`).
    pub fn widthPadded(): usize {
        return _.inner_stride;
    }

    /// Height in number of full strides (`ImgExt::height_padded`).
    pub fn heightPadded(): usize {
        const total = _.inner_buf.items.len;
        if (total % _.inner_stride != 0) {
            @panic("Invalid ImgRef params: buffer length is not a multiple of stride");
        }
        return total / _.inner_stride;
    }

    /// Immutable slice view of the underlying pixel storage.
    pub fn buf(): []const T {
        return _.inner_buf.items;
    }

    /// Mutable slice view of the underlying pixel storage.
    pub fn bufMut(*_): []T {
        return _.inner_buf.items;
    }

    /// Moves out the underlying `std.ArrayList(T)`, leaving this `ImgVec` empty.
    pub fn intoBuf(*_): std.ArrayList(T) {
        const out = _.inner_buf;
        _.inner_buf = .empty;
        return out;
    }

    /// Borrows this image as an immutable `ImgRef<T>`.
    pub fn asRef(): ImgRef<T> {
        return ImgRef<T> {
            inner_buf: _.inner_buf.items,
            inner_stride: _.inner_stride,
            inner_width: _.inner_width,
            inner_height: _.inner_height,
        };
    }

    /// Borrows this image as a mutable `ImgRefMut<T>`.
    pub fn asMut(*_): ImgRefMut<T> {
        return ImgRefMut<T>.newStride(_.inner_buf.items, _.width(), _.height(), _.inner_stride);
    }

    /// Creates a read-only sub-image view over `(left, top, w, h)`.
    pub fn subImage(left: usize, top: usize, w: usize, h: usize): ImgRef<T> {
        return _.asRef().subImage(left, top, w, h);
    }

    /// Creates a mutable sub-image view over `(left, top, w, h)`.
    pub fn subImageMut(*_, left: usize, top: usize, w: usize, h: usize): ImgRefMut<T> {
        if (top + h > _.height() || left + w > _.width()) {
            @panic("sub_image_mut out of bounds");
        }
        const start = _.inner_stride * top + left;
        const min_buf_size = if (_.inner_height > 0 && h > 0) _.inner_stride * h + w - _.inner_stride else 0;
        return ImgRefMut<T>.newStride(_.inner_buf.items[start..(start + min_buf_size)], w, h, _.inner_stride);
    }

    /// Iterates over rows as immutable slices of length `width()`.
    pub fn rows(): RowsIter<T> {
        return _.asRef().rows();
    }

    /// Iterates over rows as mutable slices of length `width()`.
    pub fn rowsMut(*_): RowsIterMut<T> {
        const min_len = computeValidMinLen(_.width(), _.height(), _.inner_stride, _.inner_buf.items.len);
        return RowsIterMut<T>.init(_.inner_buf.items[0..min_len], _.width(), _.height(), _.inner_stride);
    }

    /// Iterates over the entire buffer in chunks of `stride()`, including padding.
    pub fn rowsPadded(): RowsPaddedIter<T> {
        return RowsPaddedIter<T>.init(_.inner_buf.items, _.inner_stride);
    }

    /// Iterates over the entire buffer in mutable chunks of `stride()`, including padding.
    pub fn rowsPaddedMut(*_): RowsPaddedIterMut<T> {
        return RowsPaddedIterMut<T>.init(_.inner_buf.items, _.inner_stride);
    }

    /// Iterates over all `width() * height()` pixels by value, ignoring padding.
    pub fn pixels(): PixelsIter<T> {
        return _.asRef().pixels();
    }

    /// Iterates over all `width() * height()` pixels by immutable pointer, ignoring padding.
    pub fn pixelsRef(): PixelsRefIter<T> {
        return _.asRef().pixelsRef();
    }

    /// Iterates over all `width() * height()` pixels by mutable pointer, ignoring padding.
    pub fn pixelsMut(*_): PixelsIterMut<T> {
        return _.asMut().pixelsMut();
    }

    /// Reads the pixel at `(x, y)`.
    pub fn getPixel(x: usize, y: usize): T {
        return _.asRef().getPixel(x, y);
    }

    /// Reads the pixel at `(x, y)` using `u32` coordinates.
    pub fn getPixelU32(x: u32, y: u32): T {
        return _.asRef().getPixelU32(x, y);
    }

    /// Writes `px` to `(x, y)`.
    pub fn setPixel(*_, x: usize, y: usize, px: T) {
        if (x >= _.inner_stride) {
            @panic("x coordinate exceeds stride");
        }
        _.inner_buf.items[y * _.inner_stride + x] = px;
    }

    /// Writes `px` to `(x, y)` using `u32` coordinates.
    pub fn setPixelU32(*_, x: u32, y: u32, px: T) {
        if (_.inner_stride > MAX_DIMENSION) {
            @panic("stride exceeds u32 range");
        }
        _.setPixel(@as(usize, @intCast(x)), @as(usize, @intCast(y)), px);
    }

    /// Returns the `row_idx`-th row as an immutable slice.
    pub fn row(row_idx: usize): []const T {
        return _.asRef().row(row_idx);
    }

    /// Returns the `row_idx`-th row as a mutable slice.
    pub fn rowMut(*_, row_idx: usize): []T {
        const w = _.width();
        const start = row_idx * _.inner_stride;
        if (start + w > _.inner_buf.items.len) {
            @panic("row is out of range");
        }
        return _.inner_buf.items[start..(start + w)];
    }

    /// Compacts the backing buffer in-place so rows are contiguous (`stride == width`),
    /// truncates to `width * height`, and returns a borrowed slice view.
    ///
    /// Mirrors `Img<Vec<T>>::as_contiguous_buf`.
    pub fn asContiguousBuf(*_): []const T {
        const w = _.width();
        const h = _.height();
        const s = _.inner_stride;
        if (w != s) {
            const min_len = computeValidMinLen(w, h, s, _.inner_buf.items.len);
            let data = _.inner_buf.items[0..min_len];
            let r: usize = 1;
            while (r < h) {
                const src_start = r * s;
                const dst_start = r * w;
                let col: usize = 0;
                while (col < w) {
                    data[dst_start + col] = data[src_start + col];
                    col += 1;
                }
                r += 1;
            }
            _.inner_stride = w;
        }
        const target_len = w * h;
        if (_.inner_buf.items.len > target_len) {
            _.inner_buf.items.len = target_len;
        }
        return _.inner_buf.items;
    }

    /// Compacts the backing buffer in-place and moves ownership into an `OwnedContiguousBuf<T>`.
    ///
    /// Mirrors `Img<Vec<T>>::into_contiguous_buf`.
    pub fn intoContiguousBuf(*_): OwnedContiguousBuf<T> {
        * = _.asContiguousBuf();
        const out = _.inner_buf;
        _.inner_buf = .empty;
        return OwnedContiguousBuf<T> {
            buf: out,
            allocator: _.allocator,
            img_width: _.width(),
            img_height: _.height(),
        };
    }

    /// Creates a new `ImgVec<T>` with the same dimensions and stride backed by `replacement`.
    ///
    /// Panics if `replacement.items.len != _.inner_buf.items.len`.
    pub fn newBuf(replacement: std.ArrayList(T)): ImgVec<T> {
        if (_.inner_buf.items.len != replacement.items.len) {
            @panic("new_buf length mismatch");
        }
        return ImgVec<T>.newStride(_.allocator, replacement, _.width(), _.height(), _.inner_stride);
    }

    /// Moves this `ImgVec<T>` into an owned `ImgCow<T>`.
    pub fn intoCow(*_): ImgCow<T> {
        const list = _.intoBuf();
        return ImgCow<T> {
            inner_buf: CowBuf<T>.fromOwned(_.allocator, list),
            inner_stride: _.inner_stride,
            inner_width: _.inner_width,
            inner_height: _.inner_height,
        };
    }
}

/// Copy-on-write 2D pixel image (`Img<Cow<'a, [T]>>`).
///
/// Can hold either a borrowed slice or an owned `ArrayList(T)`.
pub struct ImgCow<T> {
    /// Borrowed or owned backing pixel buffer.
    pub inner_buf: CowBuf<T>,
    /// Number of pixels between consecutive rows.
    pub inner_stride: usize,
    /// Width of the image in pixels.
    pub inner_width: u32,
    /// Height of the image in pixels.
    pub inner_height: u32,

    /// Wraps an immutable `ImgRef<T>` as a borrowed `ImgCow<T>`.
    pub static fn fromRef(img: ImgRef<T>): ImgCow<T> {
        return ImgCow<T> {
            inner_buf: CowBuf<T>.fromBorrowed(img.inner_buf),
            inner_stride: img.inner_stride,
            inner_width: img.inner_width,
            inner_height: img.inner_height,
        };
    }

    /// Releases owned memory if this `ImgCow` is owned.
    pub fn deinit(*_) {
        _.inner_buf.deinit();
    }

    /// Width of the image in pixels.
    pub fn width(): usize {
        return @as(usize, @intCast(_.inner_width));
    }

    /// Height of the image in pixels.
    pub fn height(): usize {
        return @as(usize, @intCast(_.inner_height));
    }

    /// Stride of the image in pixels.
    pub fn stride(): usize {
        return _.inner_stride;
    }

    /// Borrows this `ImgCow<T>` as an immutable `ImgRef<T>`.
    pub fn asRef(): ImgRef<T> {
        return ImgRef<T> {
            inner_buf: _.inner_buf.asSlice(),
            inner_stride: _.inner_stride,
            inner_width: _.inner_width,
            inner_height: _.inner_height,
        };
    }

    /// Converts this `ImgCow<T>` into an owned `ImgVec<T>` (`Img<Cow<[T]>>::into_owned`).
    ///
    /// If borrowed, compacts to a contiguous `ImgVec<T>` using `allocator`.
    /// If already owned, transfers ownership directly without reallocating.
    pub fn intoOwned(*_, allocator: std.mem.Allocator): ImgVec<T> {
        if (!_.inner_buf.is_owned) {
            const view = _.asRef();
            let contig = view.toContiguousBuf(allocator);
            const owned_list = contig.buf.intoOwned(allocator);
            return ImgVec<T>.new(allocator, owned_list, contig.img_width, contig.img_height);
        }
        const alloc = _.inner_buf.allocator orelse allocator;
        const owned_list = _.inner_buf.intoOwned(alloc);
        return ImgVec<T>.newStride(alloc, owned_list, _.width(), _.height(), _.inner_stride);
    }
}
