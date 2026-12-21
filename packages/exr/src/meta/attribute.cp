// OpenEXR metadata attribute types and data structures.
// Ported from crates.io/exr@1.74.3 `src/meta/attribute.rs`.

const std = @import("std");
import {
    ExrError,
    checkedAddI32,
    checkedSubI32,
    checkedMulUsize,
    i32ToUsize,
    usizeToI32,
} from "../error.cp";
import {
    Vec2Usize,
    Vec2I32,
    Vec2F32,
    RoundingMode,
    minI32,
    maxI32,
} from "../math.cp";

/// Maximum length of short OpenEXR text identifiers (version 2 without long-names flag).
pub const MAX_TEXT_LEN_SHORT: usize = 31;
/// Maximum length of long OpenEXR text identifiers (version 2 with long-names flag).
pub const MAX_TEXT_LEN_LONG: usize = 255;

/// Standard OpenEXR attribute type names as written in file headers.
pub const TYPE_NAME_I32: []const u8 = "int";
pub const TYPE_NAME_F32: []const u8 = "float";
pub const TYPE_NAME_F64: []const u8 = "double";
pub const TYPE_NAME_RATIONAL: []const u8 = "rational";
pub const TYPE_NAME_TEXT: []const u8 = "string";
pub const TYPE_NAME_TEXT_VECTOR: []const u8 = "stringvector";
pub const TYPE_NAME_INT_RECT: []const u8 = "box2i";
pub const TYPE_NAME_FLOAT_RECT: []const u8 = "box2f";
pub const TYPE_NAME_INT_VEC2: []const u8 = "v2i";
pub const TYPE_NAME_FLOAT_VEC2: []const u8 = "v2f";
pub const TYPE_NAME_CHANNEL_LIST: []const u8 = "chlist";
pub const TYPE_NAME_CHROMATICITIES: []const u8 = "chromaticities";
pub const TYPE_NAME_COMPRESSION: []const u8 = "compression";
pub const TYPE_NAME_ENV_MAP: []const u8 = "envmap";
pub const TYPE_NAME_KEY_CODE: []const u8 = "keycode";
pub const TYPE_NAME_LINE_ORDER: []const u8 = "lineOrder";
pub const TYPE_NAME_MATRIX3X3: []const u8 = "m33f";
pub const TYPE_NAME_MATRIX4X4: []const u8 = "m44f";
pub const TYPE_NAME_PREVIEW: []const u8 = "preview";
pub const TYPE_NAME_TILE_DESC: []const u8 = "tiledesc";
pub const TYPE_NAME_TIME_CODE: []const u8 = "timecode";
pub const TYPE_NAME_BYTES: []const u8 = "bytes";

/// Standard OpenEXR block type string values for multi-part / deep headers.
pub const BLOCK_TYPE_SCAN_LINE: []const u8 = "scanlineimage";
pub const BLOCK_TYPE_TILE: []const u8 = "tiledimage";
pub const BLOCK_TYPE_DEEP_SCAN_LINE: []const u8 = "deepscanline";
pub const BLOCK_TYPE_DEEP_TILE: []const u8 = "deeptile";

/// Owned or borrowed OpenEXR text string (ASCII / UTF-8 bytes without interior NUL bytes).
pub struct Text {
    pub bytes: []const u8,
    pub owned_buf: ([]u8)?,

    /// Create an empty `Text` (does not allocate).
    pub static fn empty(): Text {
        return Text { bytes: &[], owned_buf: null };
    }

    /// Create a borrowed `Text` from a static/caller-owned byte slice (must not be freed).
    pub static fn fromBorrowed(s: []const u8): Text {
        return Text {
            bytes: s,
            owned_buf: null,
        };
    }

    /// Create an owned copy of `s` using `allocator`.
    pub static fn fromSlice(allocator: std.mem.Allocator, s: []const u8): Text ! ExrError {
        if (s.len == 0) return Text.empty();
        const buf = unsafe { allocator.alloc(u8, s.len) } catch return ExrError.OutOfMemory;
        @memcpy(buf, s);
        return Text { bytes: buf, owned_buf: buf };
    }

    /// Create an owned copy of `s`, validating that it contains no interior NUL bytes.
    pub static fn fromSliceChecked(allocator: std.mem.Allocator, s: []const u8): Text ! ExrError {
        for (b of s) {
            if (b == 0) return ExrError.Invalid;
        }
        return Text.fromSlice(allocator, s);
    }

    /// Borrow the underlying bytes.
    pub fn slice(): []const u8 {
        return _.bytes;
    }

    /// Length in bytes.
    pub fn len(): usize {
        return _.bytes.len;
    }

    /// Returns `true` if empty.
    pub fn isEmpty(): bool {
        return _.bytes.len == 0;
    }

    /// Check byte-for-byte equality with another `Text`.
    pub fn eql(other: Text): bool {
        return std.mem.eql(u8, _.bytes, other.bytes);
    }

    /// Check byte-for-byte equality with a byte slice.
    pub fn eqlSlice(other: []const u8): bool {
        return std.mem.eql(u8, _.bytes, other);
    }

    /// Case-insensitive ASCII equality check (e.g. for `"R"` vs `"r"`).
    pub fn eqCaseInsensitive(other: []const u8): bool {
        if (_.bytes.len != other.len) return false;
        let i: usize = 0;
        while (i < _.bytes.len) : (i += 1) {
            const a = std.ascii.toLower(_.bytes[i]);
            const b = std.ascii.toLower(other[i]);
            if (a != b) return false;
        }
        return true;
    }

    /// Lexicographical comparison (required for sorting OpenEXR channels alphabetically).
    pub fn order(other: Text): std.math.Order {
        return std.mem.order(u8, _.bytes, other.bytes);
    }

    /// Validate length and absence of interior NUL bytes.
    pub fn validate(null_terminated: bool, max_len: usize?): void ! ExrError {
        if (limit := max_len) {
            if (_.bytes.len > limit) return ExrError.Invalid;
        }
        if (null_terminated) {
            for (b of _.bytes) {
                if (b == 0) return ExrError.Invalid;
            }
        }
    }

    /// Returns `true` if this text requires the OpenEXR `long_names` header flag (`len > 31`).
    pub fn isLong(): bool {
        return _.bytes.len > MAX_TEXT_LEN_SHORT;
    }

    /// Clone this `Text` into a new owned copy.
    pub fn clone(allocator: std.mem.Allocator): Text ! ExrError {
        return Text.fromSlice(allocator, _.bytes);
    }

    /// Free owned memory if this `Text` owns its backing buffer.
    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (buf := _.owned_buf) {
            if (buf.len > 0) {
                unsafe { allocator.free(buf); }
            }
        }
        _.bytes = &[];
        _.owned_buf = null;
    }
}

/// Owned list of `Text` strings (OpenEXR `stringvector` attribute).
pub struct TextVector {
    pub items: []Text,

    pub static fn empty(): TextVector {
        return TextVector { items: &[] };
    }

    pub fn clone(allocator: std.mem.Allocator): TextVector ! ExrError {
        if (_.items.len == 0) return TextVector.empty();
        let out = unsafe { allocator.alloc(Text, _.items.len) } catch return ExrError.OutOfMemory;
        let i: usize = 0;
        while (i < _.items.len) : (i += 1) {
            out[i] = _.items[i].clone(allocator) catch |e| {
                let j: usize = 0;
                while (j < i) : (j += 1) {
                    out[j].deinit(allocator);
                }
                unsafe { allocator.free(out); }
                return e;
            };
        }
        return TextVector { items: out };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.items.len > 0) {
            let i: usize = 0;
            while (i < _.items.len) : (i += 1) {
                _.items[i].deinit(allocator);
            }
            unsafe { allocator.free(_.items); }
        }
        _.items = &[];
    }
}

/// Rational number (`numerator / denominator`) used for frame rates, etc.
pub struct Rational {
    pub numerator: i32,
    pub denominator: u32,

    pub static fn new(numerator: i32, denominator: u32): Rational {
        return Rational { numerator: numerator, denominator: denominator };
    }

    pub fn toF64(): f64 {
        if (_.denominator == 0) return 0.0;
        return (_.numerator as f64) / (_.denominator as f64);
    }

    pub fn eql(other: Rational): bool {
        return _.numerator == other.numerator && _.denominator == other.denominator;
    }
}

/// Rectangular integer region (`position` + `size`).
/// In OpenEXR files, stored as inclusive `[x_min, y_min, x_max, y_max]` (`box2i`).
pub struct IntegerBounds {
    pub position: Vec2I32,
    pub size: Vec2Usize,

    /// Create bounds at origin `(0, 0)` with the given dimensions.
    pub static fn fromDimensions(size: Vec2Usize): IntegerBounds {
        return IntegerBounds {
            position: Vec2I32.zero(),
            size: size,
        };
    }

    /// Create bounds at `(x, y)` with width `w` and height `h`.
    pub static fn new(x: i32, y: i32, w: usize, h: usize): IntegerBounds {
        return IntegerBounds {
            position: Vec2I32.new(x, y),
            size: Vec2Usize.new(w, h),
        };
    }

    /// Create bounds from OpenEXR inclusive `box2i` coordinates `(min_x, min_y, max_x, max_y)`.
    pub static fn fromBox2I(min_x: i32, min_y: i32, max_x: i32, max_y: i32): IntegerBounds ! ExrError {
        const w_i64: i64 = (max_x as i64) - (min_x as i64) + 1;
        const h_i64: i64 = (max_y as i64) - (min_y as i64) + 1;
        if (w_i64 < 0 || h_i64 < 0) return ExrError.InvalidBounds;
        return IntegerBounds {
            position: Vec2I32.new(min_x, min_y),
            size: Vec2Usize.new(w_i64 as usize, h_i64 as usize),
        };
    }

    /// Exclusive upper-right corner `position + size`.
    pub fn end(): Vec2I32 ! ExrError {
        const w = usizeToI32(_.size.x) catch return ExrError.IntegerOverflow;
        const h = usizeToI32(_.size.y) catch return ExrError.IntegerOverflow;
        const ex = checkedAddI32(_.position.x, w) catch return ExrError.IntegerOverflow;
        const ey = checkedAddI32(_.position.y, h) catch return ExrError.IntegerOverflow;
        return Vec2I32.new(ex, ey);
    }

    /// Inclusive maximum corner `(max_x, max_y)` as serialized in OpenEXR `box2i`.
    pub fn maxInclusive(): Vec2I32 ! ExrError {
        const end_pt = _.end() catch |e| return e;
        const mx = checkedSubI32(end_pt.x, 1) catch return ExrError.IntegerOverflow;
        const my = checkedSubI32(end_pt.y, 1) catch return ExrError.IntegerOverflow;
        return Vec2I32.new(mx, my);
    }

    /// Return a copy moved to origin `(0, 0)`.
    pub fn zeroOrigin(): IntegerBounds {
        return IntegerBounds {
            position: Vec2I32.zero(),
            size: _.size,
        };
    }

    /// Return a copy with a different origin.
    pub fn withOrigin(origin: Vec2I32): IntegerBounds {
        return IntegerBounds {
            position: origin,
            size: _.size,
        };
    }

    /// Total number of pixels (`width * height`).
    pub fn area(): usize {
        return _.size.area();
    }

    /// Checked area calculation.
    pub fn checkedArea(): usize ! ExrError {
        return checkedMulUsize(_.size.x, _.size.y);
    }

    /// Check if `point` lies inside `[position, position + size)`.
    pub fn contains(point: Vec2I32): bool {
        if (point.x < _.position.x || point.y < _.position.y) return false;
        const dx: i64 = (point.x as i64) - (_.position.x as i64);
        const dy: i64 = (point.y as i64) - (_.position.y as i64);
        return (dx as usize) < _.size.x && (dy as usize) < _.size.y;
    }

    /// Compute the intersection of two `IntegerBounds`. Returns `null` if disjoint.
    pub fn intersect(other: IntegerBounds): IntegerBounds? {
        const end_a = _.end() catch return null;
        const end_b = other.end() catch return null;
        const min_x = maxI32(_.position.x, other.position.x);
        const min_y = maxI32(_.position.y, other.position.y);
        const max_x = minI32(end_a.x, end_b.x);
        const max_y = minI32(end_a.y, end_b.y);
        if (max_x <= min_x || max_y <= min_y) return null;
        const w = (max_x - min_x) as usize;
        const h = (max_y - min_y) as usize;
        return IntegerBounds.new(min_x, min_y, w, h);
    }

    /// Validate that bounds fit within `max_size` (if provided) and do not overflow `i32`.
    pub fn validate(max_size: Vec2Usize?): void ! ExrError {
        if (_.size.x == 0 || _.size.y == 0) return ExrError.InvalidBounds;
        * = _.end() catch return ExrError.InvalidBounds;
        if (limit := max_size) {
            if (_.size.x > limit.x || _.size.y > limit.y) return ExrError.InvalidBounds;
        }
    }

    pub fn eql(other: IntegerBounds): bool {
        return _.position.eql(other.position) && _.size.eql(other.size);
    }
}

/// Alias matching upstream `IntRect`.
pub const IntRect = IntegerBounds;

/// Floating-point bounding rectangle (`box2f`).
pub struct FloatRect {
    pub min: Vec2F32,
    pub max: Vec2F32,

    pub static fn new(min_x: f32, min_y: f32, max_x: f32, max_y: f32): FloatRect {
        return FloatRect {
            min: Vec2F32.new(min_x, min_y),
            max: Vec2F32.new(max_x, max_y),
        };
    }

    pub fn eql(other: FloatRect): bool {
        return _.min.eql(other.min) && _.max.eql(other.max);
    }
}

/// Sample storage type of an OpenEXR channel.
pub enum SampleType: u32 {
    /// 32-bit unsigned integer (`UINT = 0`).
    u32 = 0,
    /// 16-bit IEEE 754 half-precision float (`HALF = 1`).
    f16 = 1,
    /// 32-bit IEEE 754 single-precision float (`FLOAT = 2`).
    f32 = 2,

    /// Number of bytes per sample for this type.
    pub fn bytesPerSample(): usize {
        return switch (_) {
            .f16 => 2,
            .f32 => 4,
            .u32 => 4,
        };
    }

    /// Decode from OpenEXR wire integer (`0 = UINT, 1 = HALF, 2 = FLOAT`).
    pub static fn fromWire(raw: u32): SampleType ! ExrError {
        return switch (raw) {
            0 => SampleType.u32,
            1 => SampleType.f16,
            2 => SampleType.f32,
            else => return ExrError.Invalid,
        };
    }

    /// Encode to OpenEXR wire integer.
    pub fn toWire(): u32 {
        return @intFromEnum(_);
    }
}

/// Description of a single image channel inside an OpenEXR `ChannelList`.
pub struct ChannelDescription {
    /// Channel name (e.g. `"R"`, `"G"`, `"B"`, `"A"`, `"Z"`, `"diffuse.R"`).
    pub name: Text,
    /// Storage data type (`u32`, `f16`, `f32`).
    pub sample_type: SampleType,
    /// Hint for lossy compression (e.g. B44/B44A) whether samples are perceptually linear.
    pub quantize_linearly: bool,
    /// Subsampling factor `(x_sampling, y_sampling)`. Must be `(1, 1)` for tiled/deep images.
    pub sampling: Vec2Usize,

    /// Create a channel description with `(1, 1)` sampling.
    pub static fn new(name: Text, sample_type: SampleType, quantize_linearly: bool): ChannelDescription {
        return ChannelDescription {
            name: name,
            sample_type: sample_type,
            quantize_linearly: quantize_linearly,
            sampling: Vec2Usize.new(1, 1),
        };
    }

    /// Create a channel description with custom subsampling.
    pub static fn withSampling(
        name: Text,
        sample_type: SampleType,
        quantize_linearly: bool,
        sampling: Vec2Usize,
    ): ChannelDescription {
        return ChannelDescription {
            name: name,
            sample_type: sample_type,
            quantize_linearly: quantize_linearly,
            sampling: sampling,
        };
    }

    /// Convenience constructor for an `F16` channel with a borrowed static name.
    pub static fn namedF16(name: []const u8, quantize_linearly: bool): ChannelDescription {
        return ChannelDescription.new(Text.fromBorrowed(name), .f16, quantize_linearly);
    }

    /// Convenience constructor for an `F32` channel with a borrowed static name.
    pub static fn namedF32(name: []const u8, quantize_linearly: bool): ChannelDescription {
        return ChannelDescription.new(Text.fromBorrowed(name), .f32, quantize_linearly);
    }

    /// Convenience constructor for a `U32` channel with a borrowed static name.
    pub static fn namedU32(name: []const u8, quantize_linearly: bool): ChannelDescription {
        return ChannelDescription.new(Text.fromBorrowed(name), .u32, quantize_linearly);
    }

    /// Number of bytes this channel occupies in the OpenEXR `chlist` attribute.
    pub fn byteSize(): usize {
        return _.name.len() + 1 + 4 + 1 + 3 + 4 + 4;
    }

    /// Number of samples in a subsampled row/column of length `resolution`.
    pub static fn subsampledPixels(resolution: usize, sampling: usize): usize {
        if (sampling <= 1) return resolution;
        return (resolution + sampling - 1) / sampling;
    }

    /// Number of pixels stored by this channel for a block of `size`.
    pub fn subsampledSize(size: Vec2Usize): Vec2Usize {
        return Vec2Usize.new(
            ChannelDescription.subsampledPixels(size.x, _.sampling.x),
            ChannelDescription.subsampledPixels(size.y, _.sampling.y),
        );
    }

    /// Validate channel name and sampling factors.
    pub fn validate(allow_sampling: bool, data_window: IntegerBounds, strict: bool): void ! ExrError {
        if (_.name.isEmpty()) return ExrError.InvalidChannelList;
        _.name.validate(true, MAX_TEXT_LEN_LONG) catch return ExrError.InvalidChannelList;
        if (_.sampling.x == 0 || _.sampling.y == 0) return ExrError.InvalidChannelList;
        if (!allow_sampling && (_.sampling.x != 1 || _.sampling.y != 1)) {
            return ExrError.InvalidChannelList;
        }
        if (strict) {
            if (_.sampling.x > 1 && (data_window.size.x % _.sampling.x != 0)) {
                return ExrError.InvalidChannelList;
            }
            if (_.sampling.y > 1 && (data_window.size.y % _.sampling.y != 0)) {
                return ExrError.InvalidChannelList;
            }
        }
    }

    pub fn clone(allocator: std.mem.Allocator): ChannelDescription ! ExrError {
        const cloned_name = _.name.clone(allocator) catch |e| return e;
        return ChannelDescription {
            name: cloned_name,
            sample_type: _.sample_type,
            quantize_linearly: _.quantize_linearly,
            sampling: _.sampling,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.name.deinit(allocator);
    }

    pub fn eql(other: ChannelDescription): bool {
        return _.name.eql(other.name) &&
            _.sample_type == other.sample_type &&
            _.quantize_linearly == other.quantize_linearly &&
            _.sampling.eql(other.sampling);
    }
}

/// Ordered list of channels in an OpenEXR header (always sorted alphabetically by name).
pub struct ChannelList {
    pub list: []ChannelDescription,
    pub bytes_per_pixel: usize,
    pub uniform_sample_type: SampleType?,

    pub static fn empty(): ChannelList {
        return ChannelList {
            list: &[],
            bytes_per_pixel: 0,
            uniform_sample_type: null,
        };
    }

    /// Build a `ChannelList` by cloning `channels`, sorting alphabetically by channel name,
    /// and precomputing `bytes_per_pixel` and `uniform_sample_type`.
    pub static fn new(allocator: std.mem.Allocator, channels: []const ChannelDescription): ChannelList ! ExrError {
        if (channels.len == 0) return ChannelList.empty();
        let out = unsafe { allocator.alloc(ChannelDescription, channels.len) } catch return ExrError.OutOfMemory;
        let i: usize = 0;
        while (i < channels.len) : (i += 1) {
            out[i] = channels[i].clone(allocator) catch |e| {
                let j: usize = 0;
                while (j < i) : (j += 1) {
                    out[j].deinit(allocator);
                }
                unsafe { allocator.free(out); }
                return e;
            };
        }
        let cl = ChannelList {
            list: out,
            bytes_per_pixel: 0,
            uniform_sample_type: null,
        };
        cl.sortByName();
        cl.recomputeStats();
        return cl;
    }

    /// Take ownership of an already-allocated slice of `ChannelDescription`, sort, and compute stats.
    pub static fn fromOwned(channels: []ChannelDescription): ChannelList {
        let cl = ChannelList {
            list: channels,
            bytes_per_pixel: 0,
            uniform_sample_type: null,
        };
        cl.sortByName();
        cl.recomputeStats();
        return cl;
    }

    /// Sort channels in ascending lexicographical order by name (insertion sort; channel lists are small).
    pub fn sortByName(*_) {
        if (_.list.len <= 1) return;
        let i: usize = 1;
        while (i < _.list.len) : (i += 1) {
            const key = _.list[i];
            let j: usize = i;
            while (j > 0 && _.list[j - 1].name.order(key.name) == .gt) {
                _.list[j] = _.list[j - 1];
                j -= 1;
            }
            _.list[j] = key;
        }
    }

    /// Recompute `bytes_per_pixel` and `uniform_sample_type`.
    pub fn recomputeStats(*_) {
        let bpp: usize = 0;
        let uniform: SampleType? = if (_.list.len > 0) _.list[0].sample_type else null;
        for (ch of _.list) {
            bpp += ch.sample_type.bytesPerSample();
            if (u := uniform) {
                if (u != ch.sample_type) {
                    uniform = null;
                }
            }
        }
        _.bytes_per_pixel = bpp;
        _.uniform_sample_type = uniform;
    }

    /// Number of channels.
    pub fn len(): usize {
        return _.list.len;
    }

    /// Find index of channel with exact name `name`.
    pub fn findIndex(name: []const u8): usize? {
        let i: usize = 0;
        while (i < _.list.len) : (i += 1) {
            if (_.list[i].name.eqlSlice(name)) return i;
        }
        return null;
    }

    /// Find channel description with exact name `name`.
    pub fn findChannel(name: []const u8): ChannelDescription? {
        if (idx := _.findIndex(name)) {
            return _.list[idx];
        }
        return null;
    }

    /// Compute exact uncompressed byte count for a rectangular block of `size` pixels.
    pub fn bytesPerBlock(size: Vec2Usize): usize ! ExrError {
        let total: usize = 0;
        for (ch of _.list) {
            const sub = ch.subsampledSize(size);
            const pixels = checkedMulUsize(sub.x, sub.y) catch return ExrError.IntegerOverflow;
            const ch_bytes = checkedMulUsize(pixels, ch.sample_type.bytesPerSample()) catch return ExrError.IntegerOverflow;
            total += ch_bytes;
        }
        return total;
    }

    /// Compute serialized byte size of the `chlist` attribute payload (including trailing NUL).
    pub fn serializedByteSize(): usize {
        let total: usize = 1; // terminating NUL byte
        for (ch of _.list) {
            total += ch.byteSize();
        }
        return total;
    }

    /// Returns `true` if any channel name exceeds 31 bytes.
    pub fn hasLongNames(): bool {
        for (ch of _.list) {
            if (ch.name.isLong()) return true;
        }
        return false;
    }

    /// Validate non-emptiness, uniqueness, sorted order, and per-channel rules.
    pub fn validate(allow_sampling: bool, data_window: IntegerBounds, strict: bool): void ! ExrError {
        if (_.list.len == 0) return ExrError.InvalidChannelList;
        let i: usize = 0;
        while (i < _.list.len) : (i += 1) {
            _.list[i].validate(allow_sampling, data_window, strict) catch |e| return e;
            if (i > 0) {
                const ord = _.list[i - 1].name.order(_.list[i].name);
                if (ord == .eq) return ExrError.InvalidChannelList;
                if (strict && ord == .gt) return ExrError.InvalidChannelList;
            }
        }
    }

    pub fn clone(allocator: std.mem.Allocator): ChannelList ! ExrError {
        return ChannelList.new(allocator, _.list);
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.list.len > 0) {
            let i: usize = 0;
            while (i < _.list.len) : (i += 1) {
                _.list[i].deinit(allocator);
            }
            unsafe { allocator.free(_.list); }
        }
        _.list = &[];
        _.bytes_per_pixel = 0;
        _.uniform_sample_type = null;
    }
}

/// Compression method applied to OpenEXR image blocks.
pub enum Compression: u8 {
    /// Store uncompressed pixel data (`NO_COMPRESSION = 0`).
    uncompressed = 0,
    /// Run-length encoding on predictor-filtered byte planes (`RLE_COMPRESSION = 1`).
    rle = 1,
    /// Zlib compression of single scanlines (`ZIPS_COMPRESSION = 2`).
    zip1 = 2,
    /// Zlib compression of blocks of 16 scanlines (`ZIP_COMPRESSION = 3`).
    zip16 = 3,
    /// Wavelet + Huffman lossless compression of 32 scanlines (`PIZ_COMPRESSION = 4`).
    piz = 4,
    /// Pixar 24-bit float truncation + delta + zlib of 16 scanlines (`PXR24_COMPRESSION = 5`).
    pxr24 = 5,
    /// Lossy 4x4 half-float block compression (`B44_COMPRESSION = 6`).
    b44 = 6,
    /// Lossy 4x4 half-float block compression with flat-block optimization (`B44A_COMPRESSION = 7`).
    b44a = 7,
    /// Lossy DCT/Huffman compression of 32 scanlines (`DWAA_COMPRESSION = 8`).
    dwaa = 8,
    /// Lossy DCT/Huffman compression of 256 scanlines (`DWAB_COMPRESSION = 9`).
    dwab = 9,

    /// Decode from OpenEXR wire byte (`0..=9`).
    pub static fn fromWire(raw: u8): Compression ! ExrError {
        return switch (raw) {
            0 => Compression.uncompressed,
            1 => Compression.rle,
            2 => Compression.zip1,
            3 => Compression.zip16,
            4 => Compression.piz,
            5 => Compression.pxr24,
            6 => Compression.b44,
            7 => Compression.b44a,
            8 => Compression.dwaa,
            9 => Compression.dwab,
            else => return ExrError.NotSupported,
        };
    }

    /// Encode to OpenEXR wire byte.
    pub fn toWire(): u8 {
        return @intFromEnum(_);
    }

    /// Number of scanlines grouped into a single scanline block for this compression method.
    pub fn scanLinesPerBlock(): usize {
        return switch (_) {
            .uncompressed, .rle, .zip1 => 1,
            .zip16, .pxr24 => 16,
            .piz, .b44, .b44a, .dwaa => 32,
            .dwab => 256,
        };
    }

    /// Whether this compression method is mathematically lossless for all sample types.
    pub fn isLossless(): bool {
        return switch (_) {
            .uncompressed, .rle, .zip1, .zip16, .piz => true,
            .pxr24, .b44, .b44a, .dwaa, .dwab => false,
        };
    }

    /// Whether this compression method supports deep data blocks.
    pub fn supportsDeepData(): bool {
        return switch (_) {
            .uncompressed, .rle, .zip1 => true,
            else => false,
        };
    }

    /// Whether this compression method supports subsampled channels.
    pub fn supportsSubsampling(): bool {
        return switch (_) {
            .b44, .b44a, .dwaa, .dwab => false,
            else => true,
        };
    }
}

/// Order in which scanlines or tiles are stored in the OpenEXR file.
pub enum LineOrder: u8 {
    /// Scanlines stored from top (`min_y`) to bottom (`max_y`).
    increasing = 0,
    /// Scanlines stored from bottom (`max_y`) to top (`min_y`).
    decreasing = 1,
    /// Tiles may appear in any order in the file.
    unspecified = 2,

    pub static fn fromWire(raw: u8): LineOrder ! ExrError {
        return switch (raw) {
            0 => LineOrder.increasing,
            1 => LineOrder.decreasing,
            2 => LineOrder.unspecified,
            else => return ExrError.Invalid,
        };
    }

    pub fn toWire(): u8 {
        return @intFromEnum(_);
    }
}

/// Resolution level layout of a tiled OpenEXR image.
pub enum LevelMode: u8 {
    /// Only one resolution level (`ONE_LEVEL = 0`).
    singular = 0,
    /// Power-of-two square mipmap pyramid (`MIPMAP_LEVELS = 1`).
    mip_map = 1,
    /// Independent X and Y power-of-two ripmap levels (`RIPMAP_LEVELS = 2`).
    rip_map = 2,

    pub static fn fromWire(raw: u8): LevelMode ! ExrError {
        return switch (raw) {
            0 => LevelMode.singular,
            1 => LevelMode.mip_map,
            2 => LevelMode.rip_map,
            else => return ExrError.Invalid,
        };
    }

    pub fn toWire(): u8 {
        return @intFromEnum(_);
    }
}

/// Tile dimensions and multi-resolution level configuration (`tiledesc` attribute).
pub struct TileDescription {
    pub tile_size: Vec2Usize,
    pub level_mode: LevelMode,
    pub rounding_mode: RoundingMode,

    pub static fn new(tile_size: Vec2Usize, level_mode: LevelMode, rounding_mode: RoundingMode): TileDescription {
        return TileDescription {
            tile_size: tile_size,
            level_mode: level_mode,
            rounding_mode: rounding_mode,
        };
    }

    /// Encode `level_mode` (low 4 bits) and `rounding_mode` (high 4 bits) into one OpenEXR byte.
    pub fn encodeModeByte(): u8 {
        const lm: u8 = _.level_mode.toWire() & 0x0F;
        const rm: u8 = (@intFromEnum(_.rounding_mode) & 0x0F) << 4;
        return lm | rm;
    }

    /// Decode `level_mode` and `rounding_mode` from one OpenEXR mode byte.
    pub static fn decodeModeByte(mode: u8, tile_size: Vec2Usize): TileDescription ! ExrError {
        const lm = LevelMode.fromWire(mode & 0x0F) catch return ExrError.InvalidTileDescription;
        const rm_raw = (mode >> 4) & 0x0F;
        const rm: RoundingMode = switch (rm_raw) {
            0 => RoundingMode.down,
            1 => RoundingMode.up,
            else => return ExrError.InvalidTileDescription,
        };
        return TileDescription {
            tile_size: tile_size,
            level_mode: lm,
            rounding_mode: rm,
        };
    }

    pub fn validate(): void ! ExrError {
        if (_.tile_size.x == 0 || _.tile_size.y == 0) return ExrError.InvalidTileDescription;
        if (_.tile_size.x > (std.math.maxInt(u32) as usize) || _.tile_size.y > (std.math.maxInt(u32) as usize)) {
            return ExrError.InvalidTileDescription;
        }
    }

    pub fn eql(other: TileDescription): bool {
        return _.tile_size.eql(other.tile_size) &&
            _.level_mode == other.level_mode &&
            _.rounding_mode == other.rounding_mode;
    }
}

/// CIE (x, y) chromaticity coordinates for red, green, blue primaries and white point.
pub struct Chromaticities {
    pub red: Vec2F32,
    pub green: Vec2F32,
    pub blue: Vec2F32,
    pub white: Vec2F32,

    /// Default ITU-R BT.709 / sRGB chromaticities.
    pub static fn rec709(): Chromaticities {
        return Chromaticities {
            red: Vec2F32.new(0.6400, 0.3300),
            green: Vec2F32.new(0.3000, 0.6000),
            blue: Vec2F32.new(0.1500, 0.0600),
            white: Vec2F32.new(0.3127, 0.3290),
        };
    }

    pub fn eql(other: Chromaticities): bool {
        return _.red.eql(other.red) &&
            _.green.eql(other.green) &&
            _.blue.eql(other.blue) &&
            _.white.eql(other.white);
    }
}

/// Environment map projection type (`envmap` attribute).
pub enum EnvironmentMap: u8 {
    /// Equirectangular latitude-longitude map (`ENVMAP_LATLONG = 0`).
    latitude_longitude = 0,
    /// Six-face cube map (`ENVMAP_CUBE = 1`).
    cube = 1,

    pub static fn fromWire(raw: u8): EnvironmentMap ! ExrError {
        return switch (raw) {
            0 => EnvironmentMap.latitude_longitude,
            1 => EnvironmentMap.cube,
            else => return ExrError.Invalid,
        };
    }

    pub fn toWire(): u8 {
        return @intFromEnum(_);
    }
}

/// Alias matching `EnvMap`.
pub const EnvMap = EnvironmentMap;

/// Motion picture film frame identifier (`keycode` attribute).
pub struct KeyCode {
    pub film_manufacturer_code: i32,
    pub film_type: i32,
    pub film_roll_prefix: i32,
    pub count: i32,
    pub perforation_offset: i32,
    pub perforations_per_frame: i32,
    pub perforations_per_count: i32,

    pub fn eql(other: KeyCode): bool {
        return _.film_manufacturer_code == other.film_manufacturer_code &&
            _.film_type == other.film_type &&
            _.film_roll_prefix == other.film_roll_prefix &&
            _.count == other.count &&
            _.perforation_offset == other.perforation_offset &&
            _.perforations_per_frame == other.perforations_per_frame &&
            _.perforations_per_count == other.perforations_per_count;
    }
}

/// SMPTE 12M time and control code (`timecode` attribute).
pub struct TimeCode {
    pub hours: u8,
    pub minutes: u8,
    pub seconds: u8,
    pub frame: u8,
    pub drop_frame: bool,
    pub color_frame: bool,
    pub field_phase: bool,
    pub binary_group_flags: [3]bool,
    pub binary_groups: [8]u8,

    /// Pack time and flags into the OpenEXR 32-bit BCD `time_and_flags` word.
    pub fn packTimeAndFlags(): u32 {
        let word: u32 = 0;
        word |= encodeBcd(_.frame) & 0x3F;
        if (_.drop_frame) word |= (1 << 6);
        if (_.color_frame) word |= (1 << 7);
        word |= (encodeBcd(_.seconds) & 0x7F) << 8;
        if (_.field_phase) word |= (1 << 15);
        word |= (encodeBcd(_.minutes) & 0x7F) << 16;
        if (_.binary_group_flags[0]) word |= (1 << 23);
        word |= (encodeBcd(_.hours) & 0x3F) << 24;
        if (_.binary_group_flags[1]) word |= (1 << 30);
        if (_.binary_group_flags[2]) word |= (1 << 31);
        return word;
    }

    /// Pack the eight 4-bit binary groups into the OpenEXR 32-bit `user_data` word.
    pub fn packUserData(): u32 {
        let word: u32 = 0;
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            const shift: u5 = (i * 4) as u5;
            word |= ((_.binary_groups[i] & 0x0F) as u32) << shift;
        }
        return word;
    }

    /// Unpack OpenEXR `time_and_flags` and `user_data` words into a `TimeCode`.
    pub static fn unpack(time_and_flags: u32, user_data: u32): TimeCode {
        let bg: [8]u8 = [0, 0, 0, 0, 0, 0, 0, 0];
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            const shift: u5 = (i * 4) as u5;
            bg[i] = ((user_data >> shift) & 0x0F) as u8;
        }
        return TimeCode {
            hours: decodeBcd((time_and_flags >> 24) & 0x3F),
            minutes: decodeBcd((time_and_flags >> 16) & 0x7F),
            seconds: decodeBcd((time_and_flags >> 8) & 0x7F),
            frame: decodeBcd(time_and_flags & 0x3F),
            drop_frame: (time_and_flags & (1 << 6)) != 0,
            color_frame: (time_and_flags & (1 << 7)) != 0,
            field_phase: (time_and_flags & (1 << 15)) != 0,
            binary_group_flags: [
                (time_and_flags & (1 << 23)) != 0,
                (time_and_flags & (1 << 30)) != 0,
                (time_and_flags & (1 << 31)) != 0,
            ],
            binary_groups: bg,
        };
    }
}

fn encodeBcd(val: u8): u32 {
    const tens: u32 = (val / 10) as u32;
    const ones: u32 = (val % 10) as u32;
    return (tens << 4) | ones;
}

fn decodeBcd(bcd: u32): u8 {
    const tens = ((bcd >> 4) & 0x0F) * 10;
    const ones = bcd & 0x0F;
    return (tens + ones) as u8;
}

/// Embedded RGBA8 thumbnail preview image (`preview` attribute).
pub struct Preview {
    pub size: Vec2Usize,
    pub pixel_data: []u8,

    pub static fn empty(): Preview {
        return Preview {
            size: Vec2Usize.zero(),
            pixel_data: &[],
        };
    }

    pub fn validate(): void ! ExrError {
        const expected = checkedMulUsize(_.size.area(), 4) catch return ExrError.Invalid;
        if (_.pixel_data.len != expected) return ExrError.Invalid;
    }

    pub fn clone(allocator: std.mem.Allocator): Preview ! ExrError {
        if (_.pixel_data.len == 0) {
            return Preview { size: _.size, pixel_data: &.{} };
        }
        const buf = unsafe { allocator.alloc(u8, _.pixel_data.len) } catch return ExrError.OutOfMemory;
        @memcpy(buf, _.pixel_data);
        return Preview { size: _.size, pixel_data: buf };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.pixel_data.len > 0) {
            unsafe { allocator.free(_.pixel_data); }
        }
        _.pixel_data = &[];
        _.size = Vec2Usize.zero();
    }
}

/// 3x3 row-major `f32` matrix (`m33f` attribute).
pub struct Matrix3x3 {
    pub data: [9]f32,

    pub static fn identity(): Matrix3x3 {
        return Matrix3x3 {
            data: [
                1.0, 0.0, 0.0,
                0.0, 1.0, 0.0,
                0.0, 0.0, 1.0,
            ],
        };
    }

    pub fn eql(other: Matrix3x3): bool {
        let i: usize = 0;
        while (i < 9) : (i += 1) {
            if (_.data[i] != other.data[i]) return false;
        }
        return true;
    }
}

/// 4x4 row-major `f32` matrix (`m44f` attribute).
pub struct Matrix4x4 {
    pub data: [16]f32,

    pub static fn identity(): Matrix4x4 {
        return Matrix4x4 {
            data: [
                1.0, 0.0, 0.0, 0.0,
                0.0, 1.0, 0.0, 0.0,
                0.0, 0.0, 1.0, 0.0,
                0.0, 0.0, 0.0, 1.0,
            ],
        };
    }

    pub fn eql(other: Matrix4x4): bool {
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            if (_.data[i] != other.data[i]) return false;
        }
        return true;
    }
}

/// Block storage format for a header part (`type` attribute in multi-part / deep EXR).
pub enum BlockType: u8 {
    scan_line = 0,
    tile = 1,
    deep_scan_line = 2,
    deep_tile = 3,

    pub fn isDeep(): bool {
        return _ == .deep_scan_line || _ == .deep_tile;
    }

    pub fn isTiled(): bool {
        return _ == .tile || _ == .deep_tile;
    }

    pub fn toWireName(): []const u8 {
        return switch (_) {
            .scan_line => BLOCK_TYPE_SCAN_LINE,
            .tile => BLOCK_TYPE_TILE,
            .deep_scan_line => BLOCK_TYPE_DEEP_SCAN_LINE,
            .deep_tile => BLOCK_TYPE_DEEP_TILE,
        };
    }

    pub static fn fromWireName(wire_name: []const u8): BlockType ! ExrError {
        if (std.mem.eql(u8, wire_name, BLOCK_TYPE_SCAN_LINE)) return .scan_line;
        if (std.mem.eql(u8, wire_name, BLOCK_TYPE_TILE)) return .tile;
        if (std.mem.eql(u8, wire_name, BLOCK_TYPE_DEEP_SCAN_LINE)) return .deep_scan_line;
        if (std.mem.eql(u8, wire_name, BLOCK_TYPE_DEEP_TILE)) return .deep_tile;
        return ExrError.Invalid;
    }
}

/// Raw custom/unrecognized attribute payload preserving its type name and raw bytes.
pub struct CustomBytes {
    pub type_name: Text,
    pub bytes: []u8,

    pub fn clone(allocator: std.mem.Allocator): CustomBytes ! ExrError {
        const tn = _.type_name.clone(allocator) catch |e| return e;
        if (_.bytes.len == 0) {
            return CustomBytes { type_name: tn, bytes: &[] };
        }
        const b = unsafe { allocator.alloc(u8, _.bytes.len) } catch {
            let tn_mut = tn;
            tn_mut.deinit(allocator);
            return ExrError.OutOfMemory;
        };
        @memcpy(b, _.bytes);
        return CustomBytes { type_name: tn, bytes: b };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.type_name.deinit(allocator);
        if (_.bytes.len > 0) {
            unsafe { allocator.free(_.bytes); }
        }
        _.bytes = &[];
    }
}

/// Tagged union of all OpenEXR header attribute values.
pub union(enum) AttributeValue {
    i32_val: i32,
    f32_val: f32,
    f64_val: f64,
    rational: Rational,
    text: Text,
    text_vector: TextVector,
    int_rect: IntegerBounds,
    float_rect: FloatRect,
    int_vec2: Vec2I32,
    float_vec2: Vec2F32,
    channel_list: ChannelList,
    chromaticities: Chromaticities,
    compression: Compression,
    environment_map: EnvironmentMap,
    key_code: KeyCode,
    line_order: LineOrder,
    matrix3x3: Matrix3x3,
    matrix4x4: Matrix4x4,
    preview: Preview,
    tile_description: TileDescription,
    time_code: TimeCode,
    block_type: BlockType,
    custom: CustomBytes,

    /// Return the OpenEXR wire type name string for this attribute value.
    pub fn kindName(): []const u8 {
        return switch (_) {
            .i32_val => TYPE_NAME_I32,
            .f32_val => TYPE_NAME_F32,
            .f64_val => TYPE_NAME_F64,
            .rational => TYPE_NAME_RATIONAL,
            .text => TYPE_NAME_TEXT,
            .text_vector => TYPE_NAME_TEXT_VECTOR,
            .int_rect => TYPE_NAME_INT_RECT,
            .float_rect => TYPE_NAME_FLOAT_RECT,
            .int_vec2 => TYPE_NAME_INT_VEC2,
            .float_vec2 => TYPE_NAME_FLOAT_VEC2,
            .channel_list => TYPE_NAME_CHANNEL_LIST,
            .chromaticities => TYPE_NAME_CHROMATICITIES,
            .compression => TYPE_NAME_COMPRESSION,
            .environment_map => TYPE_NAME_ENV_MAP,
            .key_code => TYPE_NAME_KEY_CODE,
            .line_order => TYPE_NAME_LINE_ORDER,
            .matrix3x3 => TYPE_NAME_MATRIX3X3,
            .matrix4x4 => TYPE_NAME_MATRIX4X4,
            .preview => TYPE_NAME_PREVIEW,
            .tile_description => TYPE_NAME_TILE_DESC,
            .time_code => TYPE_NAME_TIME_CODE,
            .block_type => TYPE_NAME_TEXT,
            .custom => |c| c.type_name.slice(),
        };
    }

    /// Deep-clone this attribute value.
    pub fn clone(allocator: std.mem.Allocator): AttributeValue ! ExrError {
        return switch (_) {
            .i32_val => |v| AttributeValue { i32_val: v },
            .f32_val => |v| AttributeValue { f32_val: v },
            .f64_val => |v| AttributeValue { f64_val: v },
            .rational => |v| AttributeValue { rational: v },
            .text => |v| AttributeValue { text: v.clone(allocator) catch |e| return e },
            .text_vector => |v| AttributeValue { text_vector: v.clone(allocator) catch |e| return e },
            .int_rect => |v| AttributeValue { int_rect: v },
            .float_rect => |v| AttributeValue { float_rect: v },
            .int_vec2 => |v| AttributeValue { int_vec2: v },
            .float_vec2 => |v| AttributeValue { float_vec2: v },
            .channel_list => |v| AttributeValue { channel_list: v.clone(allocator) catch |e| return e },
            .chromaticities => |v| AttributeValue { chromaticities: v },
            .compression => |v| AttributeValue { compression: v },
            .environment_map => |v| AttributeValue { environment_map: v },
            .key_code => |v| AttributeValue { key_code: v },
            .line_order => |v| AttributeValue { line_order: v },
            .matrix3x3 => |v| AttributeValue { matrix3x3: v },
            .matrix4x4 => |v| AttributeValue { matrix4x4: v },
            .preview => |v| AttributeValue { preview: v.clone(allocator) catch |e| return e },
            .tile_description => |v| AttributeValue { tile_description: v },
            .time_code => |v| AttributeValue { time_code: v },
            .block_type => |v| AttributeValue { block_type: v },
            .custom => |v| AttributeValue { custom: v.clone(allocator) catch |e| return e },
        };
    }

    /// Release any heap memory owned by this attribute value.
    pub fn deinit(*_, allocator: std.mem.Allocator) {
        switch (_.*) {
            .text => |*v| v.deinit(allocator),
            .text_vector => |*v| v.deinit(allocator),
            .channel_list => |*v| v.deinit(allocator),
            .preview => |*v| v.deinit(allocator),
            .custom => |*v| v.deinit(allocator),
            else => {},
        }
    }
}

/// Key-value pair representing a single attribute in an OpenEXR header.
pub struct NamedAttribute {
    pub name: Text,
    pub value: AttributeValue,

    pub fn clone(allocator: std.mem.Allocator): NamedAttribute ! ExrError {
        const n = _.name.clone(allocator) catch |e| return e;
        const v = _.value.clone(allocator) catch |e| {
            let n_mut = n;
            n_mut.deinit(allocator);
            return e;
        };
        return NamedAttribute { name: n, value: v };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.name.deinit(allocator);
        _.value.deinit(allocator);
    }
}

/// Dynamic map of custom header attributes (`name -> AttributeValue`).
pub struct AttributeMap {
    pub entries: std.ArrayListUnmanaged(NamedAttribute),

    pub static fn init(): AttributeMap {
        return AttributeMap {
            entries: std.ArrayListUnmanaged(NamedAttribute).empty,
        };
    }

    pub fn len(): usize {
        return _.entries.items.len;
    }

    pub fn isEmpty(): bool {
        return _.entries.items.len == 0;
    }

    pub fn get(name: []const u8): AttributeValue? {
        for (entry of _.entries.items) {
            if (entry.name.eqlSlice(name)) return entry.value;
        }
        return null;
    }

    pub fn contains(name: []const u8): bool {
        return _.get(name) != null;
    }

    /// Insert or replace an attribute by name (takes ownership of `value`).
    pub fn put(*_, allocator: std.mem.Allocator, name: []const u8, value: AttributeValue): void ! ExrError {
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            if (_.entries.items[i].name.eqlSlice(name)) {
                _.entries.items[i].value.deinit(allocator);
                _.entries.items[i].value = value;
                return;
            }
        }
        const key = Text.fromSlice(allocator, name) catch |e| return e;
        _.entries.append(allocator, NamedAttribute { name: key, value: value }) catch {
            let k_mut = key;
            k_mut.deinit(allocator);
            return ExrError.OutOfMemory;
        };
    }

    /// Remove an attribute by name if present.
    pub fn remove(*_, allocator: std.mem.Allocator, name: []const u8): bool {
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            if (_.entries.items[i].name.eqlSlice(name)) {
                _.entries.items[i].deinit(allocator);
                * = _.entries.orderedRemove(i);
                return true;
            }
        }
        return false;
    }

    pub fn hasLongNames(): bool {
        for (entry of _.entries.items) {
            if (entry.name.isLong() || entry.value.kindName().len > MAX_TEXT_LEN_SHORT) return true;
        }
        return false;
    }

    pub fn clone(allocator: std.mem.Allocator): AttributeMap ! ExrError {
        let out = AttributeMap.init();
        out.entries.ensureTotalCapacity(allocator, _.entries.items.len) catch return ExrError.OutOfMemory;
        for (entry of _.entries.items) {
            const c = entry.clone(allocator) catch |e| {
                out.deinit(allocator);
                return e;
            };
            out.entries.appendAssumeCapacity(c);
        }
        return out;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            _.entries.items[i].deinit(allocator);
        }
        _.entries.deinit(allocator);
    }
}
