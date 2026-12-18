// Core types, compression enums, ImageSize, ImageType, ImageError, and seekable byte Cursor.
// Ported 1:1 from Rust `imagesize` 0.15.0 (`src/lib.rs` and `src/container/*.rs`).
const std = @import("std");

/// Groups related compression algorithms regardless of their container format.
pub enum CompressionFamily {
    /// Block Compression family (BC1-7, also known as DXT1-5, ATI1-2)
    BlockCompression,
    /// Ericsson Texture Compression family (ETC1, ETC2 variants)
    Etc,
    /// Ericsson Alpha Compression (EAC R11, RG11)
    Eac,
    /// PowerVR Texture Compression
    Pvrtc,
    /// Adaptive Scalable Texture Compression
    Astc,
    /// Adaptive Texture Compression (Qualcomm Adreno)
    Atc,
    /// Uncompressed formats
    Uncompressed,
}

/// Compression formats for ATC containers.
/// Adaptive Texture Compression (ATC) is used primarily on Adreno GPUs.
pub enum AtcCompression {
    /// ATC RGB (no alpha)
    Rgb,
    /// ATC RGBA with explicit alpha
    RgbaExplicit,
    /// ATC RGBA with interpolated alpha
    RgbaInterpolated,
    /// Other/Unknown ATC format
    Unknown,
}

/// Compression formats for DDS containers.
/// DirectDraw Surface (DDS) files can contain various compressed and uncompressed formats.
pub enum DdsCompression {
    /// Block Compression 1 (DXT1) - RGB, 1-bit alpha
    Bc1,
    /// Block Compression 2 (DXT3) - RGBA with explicit alpha
    Bc2,
    /// Block Compression 3 (DXT5) - RGBA with interpolated alpha
    Bc3,
    /// Block Compression 4 (ATI1) - Single channel
    Bc4,
    /// Block Compression 5 (ATI2) - Two channel (RG)
    Bc5,
    /// Block Compression 6H - HDR format
    Bc6h,
    /// Block Compression 7 - High quality RGB/RGBA
    Bc7,
    /// Uncompressed RGBA32
    Rgba32,
    /// Uncompressed RGB24
    Rgb24,
    /// Other/Unknown DDS format
    Unknown,
}

/// Compression formats for HEIF containers.
pub enum Compression {
    Av1,
    Hevc,
    Jpeg,
    Unknown,
}

/// Compression formats for PKM containers (ETC/EAC family).
pub enum PkmCompression {
    /// ETC1 RGB (original format)
    Etc1,
    /// ETC2 RGB (enhanced)
    Etc2,
    /// ETC2 with 1-bit punch-through alpha
    Etc2A1,
    /// ETC2 with 8-bit alpha channel
    Etc2A8,
    /// EAC single channel (R11)
    EacR,
    /// EAC two channel (RG11)
    EacRg,
    /// EAC single channel signed (R11_SIGNED)
    EacRSigned,
    /// EAC two channel signed (RG11_SIGNED)
    EacRgSigned,
    /// Other/Unknown PKM format
    Unknown,
}

/// Compression formats for PVRTC containers.
pub enum PvrtcCompression {
    /// PVRTC 2 bits per pixel RGB
    Pvrtc2BppRgb,
    /// PVRTC 2 bits per pixel RGBA
    Pvrtc2BppRgba,
    /// PVRTC 4 bits per pixel RGB
    Pvrtc4BppRgb,
    /// PVRTC 4 bits per pixel RGBA
    Pvrtc4BppRgba,
    /// ETC2 RGB compression
    Etc2Rgb,
    /// ETC2 RGBA compression
    Etc2Rgba,
    /// ETC2 RGB with 1-bit alpha
    Etc2RgbA1,
    /// EAC R11 (single channel)
    EacR11,
    /// EAC RG11 (dual channel)
    EacRg11,
    /// Other/Unknown format
    Unknown,
}

/// An error type used in failure cases.
pub enum ImageError {
    /// Used when the given data is not a supported format.
    NotSupported,
    /// Used when the image has an invalid format.
    CorruptedImage,
    /// Used when an unexpected EOF occurs while reading image data.
    UnexpectedEof,
    /// Used when invalid data is encountered in a format header.
    InvalidData,
    /// Used when an underlying file I/O error occurs.
    IoError,
}

/// Return a human-readable description of an `ImageError` (mirrors `Display`).
pub fn formatImageError(err: ImageError): []const u8 {
    switch (err) {
        .NotSupported => return "Could not decode image",
        .CorruptedImage => return "Hit end of file before finding size",
        .UnexpectedEof => return "Unexpected end of file",
        .InvalidData => return "Invalid image header data",
        .IoError => return "I/O error while reading image",
    }
}

/// Ordering result for comparing two `ImageSize` values by pixel area.
pub enum SizeOrdering {
    Less,
    Equal,
    Greater,
}

/// Holds the size information of an image.
pub struct ImageSize {
    /// Width of an image in pixels.
    pub width: usize,
    /// Height of an image in pixels.
    pub height: usize,

    /// Return `true` if `width` and `height` are both equal to `other`.
    pub fn eql(other: ImageSize): bool {
        return _.width == other.width and _.height == other.height;
    }

    /// Compare two `ImageSize` values by total pixel area (`width * height`).
    pub fn cmp(other: ImageSize): SizeOrdering {
        const a = _.width * _.height;
        const b = other.width * other.height;
        if (a < b) {
            return SizeOrdering.Less;
        }
        if (a > b) {
            return SizeOrdering.Greater;
        }
        return SizeOrdering.Equal;
    }
}

/// Types of image formats that this crate can identify.
pub union(enum) ImageType {
    /// Animated sprite image format (Aseprite)
    Aseprite: void,
    /// Adaptive Scalable Texture Compression
    Astc: void,
    /// Adaptive Texture Compression
    Atc: AtcCompression,
    /// Standard Bitmap
    Bmp: void,
    /// DirectDraw Surface
    Dds: DdsCompression,
    /// Ericsson Texture Compression - Alpha Channel (unified with ETC2)
    Eac: PkmCompression,
    /// Ericsson Texture Compression 2 (includes ETC1, ETC2 variants)
    Etc2: PkmCompression,
    /// OpenEXR
    Exr: void,
    /// Farbfeld
    Farbfeld: void,
    /// Standard GIF
    Gif: void,
    /// Radiance HDR
    Hdr: void,
    /// High Efficiency Image Container Format
    Heif: Compression,
    /// Icon file
    Ico: void,
    /// Interleaved Bitmap
    Ilbm: void,
    /// Standard JPEG
    Jpeg: void,
    /// JPEG XL
    Jxl: void,
    /// Khronos Texture Container
    Ktx2: void,
    /// Standard PNG
    Png: void,
    /// Portable Any Map
    Pnm: void,
    /// PowerVR Texture Compression
    Pvrtc: PvrtcCompression,
    /// Photoshop Document
    Psd: void,
    /// Quite OK Image Format
    Qoi: void,
    /// Truevision Graphics Adapter
    Tga: void,
    /// Standard TIFF
    Tiff: void,
    /// Valve Texture Format
    Vtf: void,
    /// Standard WebP
    Webp: void,

    /// Returns the compression family for texture formats.
    /// Returns `null` for simple image formats like PNG, JPEG, etc.
    pub fn compressionFamily(): CompressionFamily? {
        switch (_) {
            .Dds => |compression| {
                switch (compression) {
                    .Bc1, .Bc2, .Bc3, .Bc4, .Bc5, .Bc6h, .Bc7 => return CompressionFamily.BlockCompression,
                    .Rgba32, .Rgb24 => return CompressionFamily.Uncompressed,
                    .Unknown => return null,
                }
            },
            .Etc2 => |compression| {
                switch (compression) {
                    .Etc1, .Etc2, .Etc2A1, .Etc2A8 => return CompressionFamily.Etc,
                    .EacR, .EacRg, .EacRSigned, .EacRgSigned => return CompressionFamily.Eac,
                    .Unknown => return null,
                }
            },
            .Eac => |compression| {
                switch (compression) {
                    .EacR, .EacRg, .EacRSigned, .EacRgSigned => return CompressionFamily.Eac,
                    .Etc1, .Etc2, .Etc2A1, .Etc2A8 => return CompressionFamily.Etc,
                    .Unknown => return null,
                }
            },
            .Pvrtc => |compression| {
                switch (compression) {
                    .Pvrtc2BppRgb, .Pvrtc2BppRgba, .Pvrtc4BppRgb, .Pvrtc4BppRgba => return CompressionFamily.Pvrtc,
                    .Etc2Rgb, .Etc2Rgba, .Etc2RgbA1 => return CompressionFamily.Etc,
                    .EacR11, .EacRg11 => return CompressionFamily.Eac,
                    .Unknown => return null,
                }
            },
            .Atc => |_| return CompressionFamily.Atc,
            .Astc => return CompressionFamily.Astc,
            else => return null,
        }
    }

    /// Returns `true` if the image uses block compression (BC/DXT family).
    pub fn isBlockCompressed(): bool {
        const fam = _.compressionFamily();
        if (fam == null) {
            return false;
        }
        return fam.? == CompressionFamily.BlockCompression;
    }

    /// Returns the container format name for texture/container formats, or `null` for simple formats.
    pub fn containerFormat(): ([]const u8)? {
        switch (_) {
            .Dds => |_| return "DDS",
            .Etc2 => |_| return "PKM",
            .Eac => |_| return "PKM",
            .Pvrtc => |_| return "PowerVR",
            .Atc => |_| return "PKM",
            .Astc => return "ASTC",
            .Heif => |_| return "HEIF",
            .Ktx2 => return "KTX2",
            else => return null,
        }
    }

    /// Returns `true` if the image format supports multiple compression types within the same container.
    pub fn isMultiCompressionContainer(): bool {
        switch (_) {
            .Dds => |_| return true,
            .Pvrtc => |_| return true,
            .Ktx2 => return true,
            else => return false,
        }
    }
}

/// Result of querying an `ImageSize`.
pub union(enum) ImageSizeResult {
    ok: ImageSize,
    err: ImageError,
}

/// Result of querying an `ImageType`.
pub union(enum) ImageTypeResult {
    ok: ImageType,
    err: ImageError,
}

/// Result of reading a `u8`.
pub union(enum) U8Result {
    ok: u8,
    err: ImageError,
}

/// Result of reading a `u16`.
pub union(enum) U16Result {
    ok: u16,
    err: ImageError,
}

/// Result of reading a `u32`.
pub union(enum) U32Result {
    ok: u32,
    err: ImageError,
}

/// Result of reading an `i32`.
pub union(enum) I32Result {
    ok: i32,
    err: ImageError,
}

/// Result of reading a `u64`.
pub union(enum) U64Result {
    ok: u64,
    err: ImageError,
}

/// Result of reading a `usize`.
pub union(enum) UsizeResult {
    ok: usize,
    err: ImageError,
}

/// In-memory seekable byte cursor (mirrors `std::io::Cursor<&[u8]>`).
pub struct Cursor {
    pub data: []const u8,
    pub pos: usize,

    /// Create a new cursor positioned at byte 0 of `data`.
    pub static fn new(data: []const u8): Cursor {
        return Cursor {
            data: data,
            pos: 0,
        };
    }

    /// Return the current byte position in the stream.
    pub fn streamPosition(): u64 {
        return @as(u64, @intCast(_.pos));
    }

    /// Seek to an absolute byte offset from the start of the buffer.
    pub fn seekStart(*_, offset: u64): ImageError? {
        if (offset > @as(u64, @intCast(std.math.maxInt(usize)))) {
            return ImageError.UnexpectedEof;
        }
        _.pos = @as(usize, @intCast(offset));
        return null;
    }

    /// Seek relative to the current byte position.
    pub fn seekCurrent(*_, delta: i64): ImageError? {
        const cur_i64: i64 = @as(i64, @intCast(_.pos));
        const next_i64: i64 = cur_i64 + delta;
        if (next_i64 < 0) {
            return ImageError.InvalidData;
        }
        _.pos = @as(usize, @intCast(next_i64));
        return null;
    }

    /// Seek relative to the end of the buffer.
    pub fn seekEnd(*_, delta: i64): ImageError? {
        const end_i64: i64 = @as(i64, @intCast(_.data.len));
        const next_i64: i64 = end_i64 + delta;
        if (next_i64 < 0) {
            return ImageError.InvalidData;
        }
        _.pos = @as(usize, @intCast(next_i64));
        return null;
    }

    /// Read exact `dst.len` bytes into `dst`, or return `ImageError.UnexpectedEof`.
    pub fn readExact(*_, dst: []u8): ImageError? {
        if (_.pos > _.data.len or _.data.len - _.pos < dst.len) {
            return ImageError.UnexpectedEof;
        }
        let i: usize = 0;
        while (i < dst.len) {
            dst[i] = _.data[_.pos + i];
            i += 1;
        }
        _.pos += dst.len;
        return null;
    }

    /// Read up to `dst.len` bytes into `dst`, returning the number of bytes actually read.
    pub fn read(*_, dst: []u8): usize {
        if (_.pos >= _.data.len) {
            return 0;
        }
        const avail = _.data.len - _.pos;
        const count = if (dst.len < avail) dst.len else avail;
        let i: usize = 0;
        while (i < count) {
            dst[i] = _.data[_.pos + i];
            i += 1;
        }
        _.pos += count;
        return count;
    }

    /// Read up to `min(dst.len, limit)` bytes into `dst`, returning the number of bytes read.
    pub fn readLimited(*_, dst: []u8, limit: usize): usize {
        const cap = if (dst.len < limit) dst.len else limit;
        return _.read(dst[0..cap]);
    }
}
