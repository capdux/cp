// JPEG marker constants, Annex K quantization & Huffman tables, zigzag maps, and core image types.
const std = @import("std");

pub const JpegError = error{
    InvalidSoi,
    UnexpectedEof,
    InvalidMarker,
    UnsupportedSof,
    InvalidQuantTable,
    InvalidHuffmanTable,
    InvalidFrameHeader,
    InvalidScanHeader,
    InvalidComponentCount,
    ResolutionTooLarge,
    MemoryLimitExceeded,
    CorruptBitstream,
    InvalidDimensions,
    InvalidPixelBuffer,
};

// Standard JPEG marker bytes (second byte after 0xFF)
pub const MARKER_SOI: u8 = 0xD8;
pub const MARKER_EOI: u8 = 0xD9;
pub const MARKER_SOF0: u8 = 0xC0;
pub const MARKER_SOF1: u8 = 0xC1;
pub const MARKER_SOF2: u8 = 0xC2;
pub const MARKER_DHT: u8 = 0xC4;
pub const MARKER_DQT: u8 = 0xDB;
pub const MARKER_DRI: u8 = 0xDD;
pub const MARKER_SOS: u8 = 0xDA;
pub const MARKER_APP0: u8 = 0xE0;
pub const MARKER_APP1: u8 = 0xE1;
pub const MARKER_APP14: u8 = 0xEE;
pub const MARKER_COM: u8 = 0xFE;
pub const MARKER_RST0: u8 = 0xD0;
pub const MARKER_RST7: u8 = 0xD7;

pub struct RawImageData {
    width: u32,
    height: u32,
    data: []const u8,
    comments: []const []const u8 = &.{},
}

pub struct EncodedJpeg {
    width: u32,
    height: u32,
    data: []u8,
    allocator: std.mem.Allocator,

    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.data); }
    }
}

pub struct DecodeOptions {
    color_transform: bool? = null,
    format_as_rgba: bool = true,
    tolerant_decoding: bool = true,
    max_resolution_in_mp: u64 = 100,
    max_memory_usage_in_mb: u64 = 512,
}

pub struct DecodedImage {
    width: u32,
    height: u32,
    data: []u8,
    comments: std.ArrayListUnmanaged([]u8) = .empty,
    exif_buffer: ([]u8)? = null,
    allocator: std.mem.Allocator,

    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.data); }
        for (c of _.comments.items) unsafe { _.allocator.free(c); }
        _.comments.deinit(_.allocator);
        if (ex := _.exif_buffer) unsafe { _.allocator.free(ex); }
    }
}

/// Standard JPEG zigzag scan order: maps zigzag index k (0..63) to natural 8x8 raster index.
pub const ZIGZAG: [64]u8 = [
    0,  1,  8,  16, 9,  2,  3,  10,
    17, 24, 32, 25, 18, 11, 4,  5,
    12, 19, 26, 33, 40, 48, 41, 34,
    27, 20, 13, 6,  7,  14, 21, 28,
    35, 42, 49, 56, 57, 50, 43, 36,
    29, 22, 15, 23, 30, 37, 44, 51,
    58, 59, 52, 45, 38, 31, 39, 46,
    53, 60, 61, 54, 47, 55, 62, 63,
];

/// Standard Annex K Luminance quantization table (natural 8x8 order).
pub const STD_LUMINANCE_QUANT: [64]u8 = [
    16, 11, 10, 16, 24,  40,  51,  61,
    12, 12, 14, 19, 26,  58,  60,  55,
    14, 13, 16, 24, 40,  57,  69,  56,
    14, 17, 22, 29, 51,  87,  80,  62,
    18, 22, 37, 56, 68,  109, 103, 77,
    24, 35, 55, 64, 81,  104, 113, 92,
    49, 64, 78, 87, 103, 121, 120, 101,
    72, 92, 95, 98, 112, 100, 103, 99,
];

/// Standard Annex K Chrominance quantization table (natural 8x8 order).
pub const STD_CHROMINANCE_QUANT: [64]u8 = [
    17, 18, 24, 47, 99, 99, 99, 99,
    18, 21, 26, 66, 99, 99, 99, 99,
    24, 26, 56, 99, 99, 99, 99, 99,
    47, 66, 99, 99, 99, 99, 99, 99,
    99, 99, 99, 99, 99, 99, 99, 99,
    99, 99, 99, 99, 99, 99, 99, 99,
    99, 99, 99, 99, 99, 99, 99, 99,
    99, 99, 99, 99, 99, 99, 99, 99,
];

// Standard Annex K Huffman bit-length counts (16 bytes for bit lengths 1..16) and symbol tables.
pub const STD_DC_LUMINANCE_BITS: [16]u8 = [
    0, 1, 5, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0,
];
pub const STD_DC_LUMINANCE_VALUES: [12]u8 = [
    0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11,
];

pub const STD_DC_CHROMINANCE_BITS: [16]u8 = [
    0, 3, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0,
];
pub const STD_DC_CHROMINANCE_VALUES: [12]u8 = [
    0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11,
];

pub const STD_AC_LUMINANCE_BITS: [16]u8 = [
    0, 2, 1, 3, 3, 2, 4, 3, 5, 5, 4, 4, 0, 0, 1, 0x7d,
];
pub const STD_AC_LUMINANCE_VALUES: [162]u8 = [
    0x01, 0x02, 0x03, 0x00, 0x04, 0x11, 0x05, 0x12,
    0x21, 0x31, 0x41, 0x06, 0x13, 0x51, 0x61, 0x07,
    0x22, 0x71, 0x14, 0x32, 0x81, 0x91, 0xa1, 0x08,
    0x23, 0x42, 0xb1, 0xc1, 0x15, 0x52, 0xd1, 0xf0,
    0x24, 0x33, 0x62, 0x72, 0x82, 0x09, 0x0a, 0x16,
    0x17, 0x18, 0x19, 0x1a, 0x25, 0x26, 0x27, 0x28,
    0x29, 0x2a, 0x34, 0x35, 0x36, 0x37, 0x38, 0x39,
    0x3a, 0x43, 0x44, 0x45, 0x46, 0x47, 0x48, 0x49,
    0x4a, 0x53, 0x54, 0x55, 0x56, 0x57, 0x58, 0x59,
    0x5a, 0x63, 0x64, 0x65, 0x66, 0x67, 0x68, 0x69,
    0x6a, 0x73, 0x74, 0x75, 0x76, 0x77, 0x78, 0x79,
    0x7a, 0x83, 0x84, 0x85, 0x86, 0x87, 0x88, 0x89,
    0x8a, 0x92, 0x93, 0x94, 0x95, 0x96, 0x97, 0x98,
    0x99, 0x9a, 0xa2, 0xa3, 0xa4, 0xa5, 0xa6, 0xa7,
    0xa8, 0xa9, 0xaa, 0xb2, 0xb3, 0xb4, 0xb5, 0xb6,
    0xb7, 0xb8, 0xb9, 0xba, 0xc2, 0xc3, 0xc4, 0xc5,
    0xc6, 0xc7, 0xc8, 0xc9, 0xca, 0xd2, 0xd3, 0xd4,
    0xd5, 0xd6, 0xd7, 0xd8, 0xd9, 0xda, 0xe1, 0xe2,
    0xe3, 0xe4, 0xe5, 0xe6, 0xe7, 0xe8, 0xe9, 0xea,
    0xf1, 0xf2, 0xf3, 0xf4, 0xf5, 0xf6, 0xf7, 0xf8,
    0xf9, 0xfa,
];

pub const STD_AC_CHROMINANCE_BITS: [16]u8 = [
    0, 2, 1, 2, 4, 4, 3, 4, 7, 5, 4, 4, 0, 1, 2, 0x77,
];
pub const STD_AC_CHROMINANCE_VALUES: [162]u8 = [
    0x00, 0x01, 0x02, 0x03, 0x11, 0x04, 0x05, 0x21,
    0x31, 0x06, 0x12, 0x41, 0x51, 0x07, 0x61, 0x71,
    0x13, 0x22, 0x32, 0x81, 0x08, 0x14, 0x42, 0x91,
    0xa1, 0xb1, 0xc1, 0x09, 0x23, 0x33, 0x52, 0xf0,
    0x15, 0x62, 0x72, 0xd1, 0x0a, 0x16, 0x24, 0x34,
    0xe1, 0x25, 0xf1, 0x17, 0x18, 0x19, 0x1a, 0x26,
    0x27, 0x28, 0x29, 0x2a, 0x35, 0x36, 0x37, 0x38,
    0x39, 0x3a, 0x43, 0x44, 0x45, 0x46, 0x47, 0x48,
    0x49, 0x4a, 0x53, 0x54, 0x55, 0x56, 0x57, 0x58,
    0x59, 0x5a, 0x63, 0x64, 0x65, 0x66, 0x67, 0x68,
    0x69, 0x6a, 0x73, 0x74, 0x75, 0x76, 0x77, 0x78,
    0x79, 0x7a, 0x82, 0x83, 0x84, 0x85, 0x86, 0x87,
    0x88, 0x89, 0x8a, 0x92, 0x93, 0x94, 0x95, 0x96,
    0x97, 0x98, 0x99, 0x9a, 0xa2, 0xa3, 0xa4, 0xa5,
    0xa6, 0xa7, 0xa8, 0xa9, 0xaa, 0xb2, 0xb3, 0xb4,
    0xb5, 0xb6, 0xb7, 0xb8, 0xb9, 0xba, 0xc2, 0xc3,
    0xc4, 0xc5, 0xc6, 0xc7, 0xc8, 0xc9, 0xca, 0xd2,
    0xd3, 0xd4, 0xd5, 0xd6, 0xd7, 0xd8, 0xd9, 0xda,
    0xe2, 0xe3, 0xe4, 0xe5, 0xe6, 0xe7, 0xe8, 0xe9,
    0xea, 0xf2, 0xf3, 0xf4, 0xf5, 0xf6, 0xf7, 0xf8,
    0xf9, 0xfa,
];

/// Scale a standard quantization table by JPEG quality (1..100) per IJG formula.
pub fn scaleQuantTable(base: *const [64]u8, quality_in: u8): [64]u8 {
    let q: u32 = quality_in;
    if (q < 1) q = 1;
    if (q > 100) q = 100;
    const sf: u32 = if (q < 50) (5000 / q) else (200 - q * 2);

    let out: [64]u8 = undefined;
    for (i of 0..64) {
        let v: u32 = (@as(u32, base[i]) * sf + 50) / 100;
        if (v < 1) v = 1;
        if (v > 255) v = 255;
        out[i] = @intCast(v);
    }
    return out;
}

/// Clamp a float or integer to [0, 255].
pub fn clampU8(v: i32): u8 {
    if (v <= 0) return 0;
    if (v >= 255) return 255;
    return @intCast(v);
}

pub fn clampF32ToU8(v: f32): u8 {
    if (v <= 0.0) return 0;
    if (v >= 255.0) return 255;
    return @intFromFloat(v + 0.5);
}
