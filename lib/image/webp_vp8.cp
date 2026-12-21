// ============================================================================
// lib/image/webp_vp8.cp — Pure CP RFC 6386 VP8 Lossy Keyframe Encoder
// Zero external dependencies. Produces 100% RFC 6386 compliant RIFF/WEBP/`VP8 `
// lossy keyframe bitstreams decodable by Chromium, libwebp, Pillow, and ffmpeg.
// ============================================================================

const std = @import("std");
import { OwnedBytes } from "cap:col";

pub err WebpError {
    InvalidDimensions,
    DimensionTooLarge,
    InvalidBufferLength,
    OutOfMemory,
}

const VP8_MAX_DIM: u32 = 16383;

const ZIGZAG: [16]usize = [
    0, 1, 4, 8,
    5, 2, 3, 6,
    9, 12, 13, 10,
    7, 11, 14, 15,
];

const COEFF_BANDS: [16]usize = [
    0, 1, 2, 3, 6, 4, 5, 6,
    6, 6, 6, 6, 6, 6, 6, 7,
];

// RFC 6386 §14.1 Quantization lookup tables
const DC_QLOOKUP: [128]i32 = [
    4, 5, 6, 7, 8, 9, 10, 10, 11, 12, 13, 14, 15, 16, 17, 17,
    18, 19, 20, 20, 21, 21, 22, 22, 23, 23, 24, 25, 25, 26, 27, 28,
    29, 30, 31, 32, 33, 34, 35, 36, 37, 37, 38, 39, 40, 41, 42, 43,
    44, 45, 46, 46, 47, 48, 49, 50, 51, 52, 53, 54, 55, 56, 57, 58,
    59, 60, 61, 62, 63, 64, 65, 66, 67, 68, 69, 70, 71, 72, 73, 74,
    75, 76, 76, 77, 78, 79, 80, 81, 82, 83, 84, 85, 86, 87, 88, 89,
    91, 93, 95, 96, 98, 100, 101, 102, 104, 106, 108, 110, 112, 114, 116, 118,
    122, 124, 126, 128, 130, 132, 134, 136, 138, 140, 143, 145, 148, 151, 154, 157,
];

const AC_QLOOKUP: [128]i32 = [
    4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19,
    20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35,
    36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 46, 47, 48, 49, 50, 51,
    52, 53, 54, 55, 56, 57, 58, 60, 62, 64, 66, 68, 70, 72, 74, 76,
    78, 80, 82, 84, 86, 88, 90, 92, 94, 96, 98, 100, 102, 104, 106, 108,
    110, 112, 114, 116, 119, 122, 125, 128, 131, 134, 137, 140, 143, 146, 149, 152,
    155, 158, 161, 164, 167, 170, 173, 177, 181, 185, 189, 193, 197, 201, 205, 209,
    213, 217, 221, 225, 229, 234, 239, 245, 249, 254, 259, 264, 269, 274, 279, 284,
];

const CAT1_PROBS: [1]u8 = [159];
const CAT2_PROBS: [2]u8 = [165, 145];
const CAT3_PROBS: [3]u8 = [173, 148, 140];
const CAT4_PROBS: [4]u8 = [176, 155, 140, 135];
const CAT5_PROBS: [5]u8 = [180, 157, 141, 134, 130];
const CAT6_PROBS: [11]u8 = [254, 254, 243, 230, 196, 177, 153, 140, 133, 130, 129];

// RFC 6386 §13.4 Default Coefficient Probabilities [4][8][3][11]
const DEFAULT_COEFF_PROBS: [4][8][3][11]u8 = [
    // Type 0: Y after Y2
    [
        [ [128,128,128,128,128,128,128,128,128,128,128], [128,128,128,128,128,128,128,128,128,128,128], [128,128,128,128,128,128,128,128,128,128,128] ],
        [ [253,136,254,255,228,219,128,128,128,128,128], [189,129,242,255,227,213,255,219,128,128,128], [106,126,227,252,214,209,255,255,128,128,128] ],
        [ [1,98,248,255,236,226,255,255,128,128,128], [181,133,238,254,221,234,255,154,128,128,128], [78,134,202,247,198,180,255,219,128,128,128] ],
        [ [1,185,249,255,243,255,128,128,128,128,128], [184,150,247,255,236,224,128,128,128,128,128], [77,110,216,255,236,230,128,128,128,128,128] ],
        [ [1,101,251,255,241,255,128,128,128,128,128], [170,139,241,252,236,209,255,255,128,128,128], [37,116,196,243,228,255,255,255,128,128,128] ],
        [ [1,204,254,255,245,255,128,128,128,128,128], [207,160,250,255,238,128,128,128,128,128,128], [102,103,231,255,211,171,128,128,128,128,128] ],
        [ [1,152,252,255,240,255,128,128,128,128,128], [177,135,243,255,234,225,128,128,128,128,128], [80,129,211,255,194,224,128,128,128,128,128] ],
        [ [1,1,255,128,128,128,128,128,128,128,128], [246,1,255,128,128,128,128,128,128,128,128], [255,128,128,128,128,128,128,128,128,128,128] ],
    ],
    // Type 1: Y2
    [
        [ [198,35,237,223,193,187,162,160,145,155,62], [131,45,198,221,172,176,220,157,252,221,1], [68,47,146,208,149,167,221,162,255,223,128] ],
        [ [1,149,241,255,221,224,255,255,128,128,128], [184,141,234,253,222,220,255,199,128,128,128], [81,99,181,242,176,190,249,202,255,255,128] ],
        [ [1,129,232,253,214,197,242,196,255,255,128], [99,121,210,250,201,198,255,202,128,128,128], [23,91,163,242,170,187,247,210,255,255,128] ],
        [ [1,200,246,255,234,255,128,128,128,128,128], [109,178,241,255,231,245,255,255,128,128,128], [44,130,201,253,205,192,255,255,128,128,128] ],
        [ [1,132,239,251,219,209,255,165,128,128,128], [94,136,225,251,218,190,255,255,128,128,128], [22,100,174,245,186,161,255,199,128,128,128] ],
        [ [1,182,249,255,232,235,128,128,128,128,128], [124,143,241,255,227,234,128,128,128,128,128], [35,77,181,251,193,211,255,205,128,128,128] ],
        [ [1,157,247,255,236,231,255,255,128,128,128], [121,141,235,255,225,227,255,255,128,128,128], [45,99,188,251,195,217,255,224,128,128,128] ],
        [ [1,1,251,255,213,255,128,128,128,128,128], [203,1,248,255,255,128,128,128,128,128,128], [137,1,177,255,224,255,128,128,128,128,128] ],
    ],
    // Type 2: UV
    [
        [ [253,9,248,251,207,208,255,192,128,128,128], [175,13,224,243,193,185,249,198,255,255,128], [73,17,171,221,161,179,236,167,255,234,128] ],
        [ [1,95,247,253,212,183,255,255,128,128,128], [239,90,244,250,211,209,255,255,128,128,128], [155,77,195,248,188,195,255,255,128,128,128] ],
        [ [1,24,239,251,218,219,255,205,128,128,128], [201,51,219,255,196,186,128,128,128,128,128], [69,46,190,239,201,218,255,228,128,128,128] ],
        [ [1,191,251,255,255,128,128,128,128,128,128], [223,165,249,255,213,255,128,128,128,128,128], [141,124,248,255,255,128,128,128,128,128,128] ],
        [ [1,16,248,255,255,128,128,128,128,128,128], [190,36,230,255,236,255,128,128,128,128,128], [149,1,255,128,128,128,128,128,128,128,128] ],
        [ [1,226,255,128,128,128,128,128,128,128,128], [247,192,255,128,128,128,128,128,128,128,128], [240,128,255,128,128,128,128,128,128,128,128] ],
        [ [1,134,252,255,255,128,128,128,128,128,128], [213,62,250,255,255,128,128,128,128,128,128], [55,93,255,128,128,128,128,128,128,128,128] ],
        [ [128,128,128,128,128,128,128,128,128,128,128], [128,128,128,128,128,128,128,128,128,128,128], [128,128,128,128,128,128,128,128,128,128,128] ],
    ],
    // Type 3: Y without Y2 (unused in 16x16 DC_PRED mode, kept for table completeness)
    [
        [ [202,24,213,235,186,191,220,160,240,175,255], [126,38,182,232,169,184,228,174,255,187,128], [61,46,138,219,151,178,240,170,255,216,128] ],
        [ [1,112,230,250,199,191,247,159,255,255,128], [166,109,228,252,211,215,255,174,128,128,128], [39,77,162,232,172,180,245,178,255,255,128] ],
        [ [1,52,220,246,198,199,249,220,255,255,128], [124,74,191,243,183,193,250,221,255,255,128], [24,71,130,219,154,170,243,182,255,255,128] ],
        [ [1,182,225,249,219,240,255,224,128,128,128], [149,150,226,252,216,205,255,171,128,128,128], [28,108,170,242,183,194,254,223,255,255,128] ],
        [ [1,81,230,252,204,203,255,192,128,128,128], [123,102,209,247,188,196,255,233,128,128,128], [20,95,153,243,164,173,255,203,128,128,128] ],
        [ [1,222,248,255,216,213,128,128,128,128,128], [168,175,246,252,235,205,255,255,128,128,128], [47,116,215,255,211,212,255,255,128,128,128] ],
        [ [1,121,236,253,212,214,255,255,128,128,128], [141,84,213,252,201,202,255,219,128,128,128], [42,80,160,240,162,185,255,205,128,128,128] ],
        [ [1,1,255,128,128,128,128,128,128,128,128], [244,1,255,128,128,128,128,128,128,128,128], [238,1,255,128,128,128,128,128,128,128,128] ],
    ],
];

// RFC 6386 §13.4 Coefficient Update Probabilities [4][8][3][11]
const COEFF_UPDATE_PROBS: [4][8][3][11]u8 = [
    [
        [ [255,255,255,255,255,255,255,255,255,255,255], [255,255,255,255,255,255,255,255,255,255,255], [255,255,255,255,255,255,255,255,255,255,255] ],
        [ [176,246,255,255,255,255,255,255,255,255,255], [223,241,252,255,255,255,255,255,255,255,255], [249,253,253,255,255,255,255,255,255,255,255] ],
        [ [255,244,252,255,255,255,255,255,255,255,255], [234,254,254,255,255,255,255,255,255,255,255], [253,255,255,255,255,255,255,255,255,255,255] ],
        [ [255,246,254,255,255,255,255,255,255,255,255], [239,253,254,255,255,255,255,255,255,255,255], [254,255,254,255,255,255,255,255,255,255,255] ],
        [ [255,248,254,255,255,255,255,255,255,255,255], [251,255,254,255,255,255,255,255,255,255,255], [255,255,255,255,255,255,255,255,255,255,255] ],
        [ [255,253,254,255,255,255,255,255,255,255,255], [251,254,254,255,255,255,255,255,255,255,255], [254,255,254,255,255,255,255,255,255,255,255] ],
        [ [255,254,253,255,254,255,255,255,255,255,255], [250,255,254,255,254,255,255,255,255,255,255], [254,255,255,255,255,255,255,255,255,255,255] ],
        [ [255,255,255,255,255,255,255,255,255,255,255], [255,255,255,255,255,255,255,255,255,255,255], [255,255,255,255,255,255,255,255,255,255,255] ],
    ],
    [
        [ [217,255,255,255,255,255,255,255,255,255,255], [225,252,241,253,255,255,254,255,255,255,255], [234,250,241,250,253,255,253,254,255,255,255] ],
        [ [255,254,255,255,255,255,255,255,255,255,255], [223,254,254,255,255,255,255,255,255,255,255], [238,253,254,254,255,255,255,255,255,255,255] ],
        [ [255,248,254,255,255,255,255,255,255,255,255], [249,254,255,255,255,255,255,255,255,255,255], [255,255,255,255,255,255,255,255,255,255,255] ],
        [ [255,253,255,255,255,255,255,255,255,255,255], [247,254,255,255,255,255,255,255,255,255,255], [255,255,255,255,255,255,255,255,255,255,255] ],
        [ [255,253,254,255,255,255,255,255,255,255,255], [252,255,255,255,255,255,255,255,255,255,255], [255,255,255,255,255,255,255,255,255,255,255] ],
        [ [255,254,254,255,255,255,255,255,255,255,255], [253,255,255,255,255,255,255,255,255,255,255], [255,255,255,255,255,255,255,255,255,255,255] ],
        [ [255,254,253,255,255,255,255,255,255,255,255], [250,255,255,255,255,255,255,255,255,255,255], [254,255,255,255,255,255,255,255,255,255,255] ],
        [ [255,255,255,255,255,255,255,255,255,255,255], [255,255,255,255,255,255,255,255,255,255,255], [255,255,255,255,255,255,255,255,255,255,255] ],
    ],
    [
        [ [186,251,250,255,255,255,255,255,255,255,255], [234,251,244,254,255,255,255,255,255,255,255], [251,251,243,253,254,255,254,255,255,255,255] ],
        [ [255,253,254,255,255,255,255,255,255,255,255], [236,253,254,255,255,255,255,255,255,255,255], [251,253,253,254,254,255,255,255,255,255,255] ],
        [ [255,254,254,255,255,255,255,255,255,255,255], [254,254,254,255,255,255,255,255,255,255,255], [255,255,255,255,255,255,255,255,255,255,255] ],
        [ [255,254,255,255,255,255,255,255,255,255,255], [254,254,255,255,255,255,255,255,255,255,255], [254,255,255,255,255,255,255,255,255,255,255] ],
        [ [255,255,255,255,255,255,255,255,255,255,255], [254,255,255,255,255,255,255,255,255,255,255], [255,255,255,255,255,255,255,255,255,255,255] ],
        [ [255,255,255,255,255,255,255,255,255,255,255], [255,255,255,255,255,255,255,255,255,255,255], [255,255,255,255,255,255,255,255,255,255,255] ],
        [ [255,255,255,255,255,255,255,255,255,255,255], [255,255,255,255,255,255,255,255,255,255,255], [255,255,255,255,255,255,255,255,255,255,255] ],
        [ [255,255,255,255,255,255,255,255,255,255,255], [255,255,255,255,255,255,255,255,255,255,255], [255,255,255,255,255,255,255,255,255,255,255] ],
    ],
    [
        [ [248,255,255,255,255,255,255,255,255,255,255], [250,254,252,254,255,255,255,255,255,255,255], [248,254,249,253,255,255,255,255,255,255,255] ],
        [ [255,253,253,255,255,255,255,255,255,255,255], [246,253,253,255,255,255,255,255,255,255,255], [252,254,251,254,254,255,255,255,255,255,255] ],
        [ [255,254,252,255,255,255,255,255,255,255,255], [248,254,253,255,255,255,255,255,255,255,255], [253,255,254,254,255,255,255,255,255,255,255] ],
        [ [255,251,254,255,255,255,255,255,255,255,255], [245,251,254,255,255,255,255,255,255,255,255], [253,253,254,255,255,255,255,255,255,255,255] ],
        [ [255,251,253,255,255,255,255,255,255,255,255], [252,253,254,255,255,255,255,255,255,255,255], [255,254,255,255,255,255,255,255,255,255,255] ],
        [ [255,252,255,255,255,255,255,255,255,255,255], [249,255,254,255,255,255,255,255,255,255,255], [255,255,254,255,255,255,255,255,255,255,255] ],
        [ [255,255,253,255,255,255,255,255,255,255,255], [250,255,255,255,255,255,255,255,255,255,255], [255,255,255,255,255,255,255,255,255,255,255] ],
        [ [255,255,255,255,255,255,255,255,255,255,255], [254,255,255,255,255,255,255,255,255,255,255], [255,255,255,255,255,255,255,255,255,255,255] ],
    ],
];

// RFC 6386 §7.3 Arithmetic Boolean Encoder
struct Vp8BoolEncoder {
    alloc: std.mem.Allocator,
    out: OwnedBytes,
    range: u32,
    bottom: u32,
    bit_count: i32,

    static fn init(alloc: std.mem.Allocator): Vp8BoolEncoder {
        return Vp8BoolEncoder{
            alloc: alloc,
            out: OwnedBytes.init(alloc),
            range: 255,
            bottom: 0,
            bit_count: 24,
        };
    }

    fn deinit(*_) {
        _.out.deinit();
    }

    fn addOneToOutput(*_) {
        let buf = _.out.asMutSlice();
        let i: usize = buf.len;
        while (i > 0) {
            i -= 1;
            if (buf[i] == 255) {
                buf[i] = 0;
            } else {
                buf[i] += 1;
                return;
            }
        }
    }

    fn putBit(*_, bit: u1, prob: u8): void ! WebpError {
        const split: u32 = 1 + (((_.range - 1) * (prob as u32)) >> 8);
        if (bit != 0) {
            _.bottom += split;
            _.range -= split;
        } else {
            _.range = split;
        }
        while (_.range < 128) {
            _.range <<= 1;
            if ((_.bottom & 0x80000000) != 0) {
                _.addOneToOutput();
            }
            _.bottom <<= 1;
            _.bit_count -= 1;
            if (_.bit_count == 0) {
                _.out.appendByte(((_.bottom >> 24) & 0xFF) as u8) catch return WebpError.OutOfMemory;
                _.bottom &= 0x00FFFFFF;
                _.bit_count = 8;
            }
        }
    }

    fn putLiteral(*_, val: u32, nbits: u5): void ! WebpError {
        let i: i32 = (nbits as i32) - 1;
        while (i >= 0) : (i -= 1) {
            const sh: u5 = i as u5;
            const b: u1 = ((val >> sh) & 1) as u1;
            _.putBit(b, 128)?;
        }
    }

    fn flush(*_): void ! WebpError {
        let k: usize = 0;
        while (k < 32) : (k += 1) {
            _.putBit(0, 128)?;
        }
    }
}

fn clampU8(v: i32): u8 {
    if (v < 0) return 0;
    if (v > 255) return 255;
    return v as u8;
}

// Forward 4x4 DCT (RFC 6386 §14.3 matching integer DCT)
fn fdct4x4(input: *[16]i32, out: *[16]i32) {
    let tmp: [16]i32 = [0; 16];
    let i: usize = 0;
    while (i < 4) : (i += 1) {
        const off = i * 4;
        const a1 = (input[off + 0] + input[off + 3]) * 8;
        const b1 = (input[off + 1] + input[off + 2]) * 8;
        const c1 = (input[off + 1] - input[off + 2]) * 8;
        const d1 = (input[off + 0] - input[off + 3]) * 8;
        tmp[off + 0] = a1 + b1;
        tmp[off + 2] = a1 - b1;
        tmp[off + 1] = (c1 * 2217 + d1 * 5352 + 14500) >> 12;
        tmp[off + 3] = (d1 * 2217 - c1 * 5352 + 7500) >> 12;
    }
    i = 0;
    while (i < 4) : (i += 1) {
        const a1 = tmp[0 * 4 + i] + tmp[3 * 4 + i];
        const b1 = tmp[1 * 4 + i] + tmp[2 * 4 + i];
        const c1 = tmp[1 * 4 + i] - tmp[2 * 4 + i];
        const d1 = tmp[0 * 4 + i] - tmp[3 * 4 + i];
        out[0 * 4 + i] = (a1 + b1 + 7) >> 4;
        out[2 * 4 + i] = (a1 - b1 + 7) >> 4;
        out[1 * 4 + i] = ((c1 * 2217 + d1 * 5352 + 12000) >> 16) + (if (d1 != 0) @as(i32, 1) else @as(i32, 0));
        out[3 * 4 + i] = (d1 * 2217 - c1 * 5352 + 51000) >> 16;
    }
}

// Inverse 4x4 DCT (RFC 6386 §14.3 exact decoder specification)
fn idct4x4(input: *[16]i32, out: *[16]i32) {
    const cospi8sqrt2minus1: i32 = 20091;
    const sinpi8sqrt2: i32 = 35468;
    let tmp: [16]i32 = [0; 16];
    let i: usize = 0;
    while (i < 4) : (i += 1) {
        const a1 = input[0 * 4 + i] + input[2 * 4 + i];
        const b1 = input[0 * 4 + i] - input[2 * 4 + i];
        const t1 = (input[1 * 4 + i] * sinpi8sqrt2) >> 16;
        const t2 = input[3 * 4 + i] + ((input[3 * 4 + i] * cospi8sqrt2minus1) >> 16);
        const c1 = t1 - t2;
        const t3 = input[1 * 4 + i] + ((input[1 * 4 + i] * cospi8sqrt2minus1) >> 16);
        const t4 = (input[3 * 4 + i] * sinpi8sqrt2) >> 16;
        const d1 = t3 + t4;
        tmp[0 * 4 + i] = a1 + d1;
        tmp[3 * 4 + i] = a1 - d1;
        tmp[1 * 4 + i] = b1 + c1;
        tmp[2 * 4 + i] = b1 - c1;
    }
    i = 0;
    while (i < 4) : (i += 1) {
        const off = i * 4;
        const a1 = tmp[off + 0] + tmp[off + 2];
        const b1 = tmp[off + 0] - tmp[off + 2];
        const t1 = (tmp[off + 1] * sinpi8sqrt2) >> 16;
        const t2 = tmp[off + 3] + ((tmp[off + 3] * cospi8sqrt2minus1) >> 16);
        const c1 = t1 - t2;
        const t3 = tmp[off + 1] + ((tmp[off + 1] * cospi8sqrt2minus1) >> 16);
        const t4 = (tmp[off + 3] * sinpi8sqrt2) >> 16;
        const d1 = t3 + t4;
        out[off + 0] = (a1 + d1 + 4) >> 3;
        out[off + 3] = (a1 - d1 + 4) >> 3;
        out[off + 1] = (b1 + c1 + 4) >> 3;
        out[off + 2] = (b1 - c1 + 4) >> 3;
    }
}

// Forward 4x4 Walsh-Hadamard Transform (Y2 DC block)
fn fwht4x4(input: *[16]i32, out: *[16]i32) {
    let tmp: [16]i32 = [0; 16];
    let i: usize = 0;
    while (i < 4) : (i += 1) {
        const off = i * 4;
        const a1 = input[off + 0] + input[off + 3];
        const b1 = input[off + 1] + input[off + 2];
        const c1 = input[off + 1] - input[off + 2];
        const d1 = input[off + 0] - input[off + 3];
        tmp[off + 0] = a1 + b1;
        tmp[off + 1] = c1 + d1;
        tmp[off + 2] = a1 - b1;
        tmp[off + 3] = d1 - c1;
    }
    i = 0;
    while (i < 4) : (i += 1) {
        const a1 = tmp[0 * 4 + i] + tmp[3 * 4 + i];
        const b1 = tmp[1 * 4 + i] + tmp[2 * 4 + i];
        const c1 = tmp[1 * 4 + i] - tmp[2 * 4 + i];
        const d1 = tmp[0 * 4 + i] - tmp[3 * 4 + i];
        out[0 * 4 + i] = @divTrunc(a1 + b1, 2);
        out[1 * 4 + i] = @divTrunc(c1 + d1, 2);
        out[2 * 4 + i] = @divTrunc(a1 - b1, 2);
        out[3 * 4 + i] = @divTrunc(d1 - c1, 2);
    }
}

// Inverse 4x4 Walsh-Hadamard Transform (RFC 6386 §14.3 exact decoder specification)
fn iwht4x4(input: *[16]i32, out: *[16]i32) {
    let tmp: [16]i32 = [0; 16];
    let i: usize = 0;
    while (i < 4) : (i += 1) {
        const a1 = input[0 * 4 + i] + input[3 * 4 + i];
        const b1 = input[1 * 4 + i] + input[2 * 4 + i];
        const c1 = input[1 * 4 + i] - input[2 * 4 + i];
        const d1 = input[0 * 4 + i] - input[3 * 4 + i];
        tmp[0 * 4 + i] = a1 + b1;
        tmp[1 * 4 + i] = c1 + d1;
        tmp[2 * 4 + i] = a1 - b1;
        tmp[3 * 4 + i] = d1 - c1;
    }
    i = 0;
    while (i < 4) : (i += 1) {
        const off = i * 4;
        const a1 = tmp[off + 0] + tmp[off + 3];
        const b1 = tmp[off + 1] + tmp[off + 2];
        const c1 = tmp[off + 1] - tmp[off + 2];
        const d1 = tmp[off + 0] - tmp[off + 3];
        out[off + 0] = (a1 + b1 + 3) >> 3;
        out[off + 1] = (c1 + d1 + 3) >> 3;
        out[off + 2] = (a1 - b1 + 3) >> 3;
        out[off + 3] = (d1 - c1 + 3) >> 3;
    }
}

fn quantizeCoeff(val: i32, q: i32): i32 {
    if (q <= 0) return val;
    const sign: i32 = if (val < 0) -1 else 1;
    const av: i32 = if (val < 0) -val else val;
    let qv: i32 = @divTrunc(av + (q >> 1), q);
    if (qv > 2047) qv = 2047;
    return sign * qv;
}

fn encodeExtraBits(enc: *Vp8BoolEncoder, extra: u32, probs: []const u8): void ! WebpError {
    let i: usize = 0;
    while (i < probs.len) : (i += 1) {
        const shift: u5 = (probs.len - 1 - i) as u5;
        const b: u1 = ((extra >> shift) & 1) as u1;
        enc.putBit(b, probs[i])?;
    }
}

// RFC 6386 §13.2 Encode a single 4x4 quantized block in zigzag order. Returns 1 if any coeff != 0, else 0.
fn encodeBlock(
    enc: *Vp8BoolEncoder,
    qcoeffs: *[16]i32,
    plane_type: usize,
    first_coeff: usize,
    init_ctx: usize,
): u8 ! WebpError {
    let last_nz: i32 = -1;
    let i: usize = first_coeff;
    while (i < 16) : (i += 1) {
        if (qcoeffs[ZIGZAG[i]] != 0) {
            last_nz = i as i32;
        }
    }
    if (last_nz < 0) {
        const p0 = DEFAULT_COEFF_PROBS[plane_type][COEFF_BANDS[first_coeff]][init_ctx][0];
        enc.putBit(0, p0)?;
        return 0;
    }

    let ctx: usize = init_ctx;
    let prev_was_zero: bool = false;
    i = first_coeff;
    while (i <= (last_nz as usize)) : (i += 1) {
        const p = DEFAULT_COEFF_PROBS[plane_type][COEFF_BANDS[i]][ctx];
        if (!prev_was_zero) {
            enc.putBit(1, p[0])?; // not EOB
        }
        const v = qcoeffs[ZIGZAG[i]];
        if (v == 0) {
            enc.putBit(0, p[1])?;
            ctx = 0;
            prev_was_zero = true;
            continue;
        }
        prev_was_zero = false;
        enc.putBit(1, p[1])?;
        const av: u32 = (if (v < 0) -v else v) as u32;
        if (av == 1) {
            enc.putBit(0, p[2])?;
            ctx = 1;
        } else {
            enc.putBit(1, p[2])?;
            if (av <= 4) {
                enc.putBit(0, p[3])?;
                if (av == 2) {
                    enc.putBit(0, p[4])?;
                } else {
                    enc.putBit(1, p[4])?;
                    enc.putBit(if (av == 4) 1 else 0, p[5])?;
                }
            } else {
                enc.putBit(1, p[3])?;
                if (av <= 10) {
                    enc.putBit(0, p[6])?;
                    if (av <= 6) {
                        enc.putBit(0, p[7])?;
                        encodeExtraBits(enc, av - 5, CAT1_PROBS[0..])?;
                    } else {
                        enc.putBit(1, p[7])?;
                        encodeExtraBits(enc, av - 7, CAT2_PROBS[0..])?;
                    }
                } else {
                    enc.putBit(1, p[6])?;
                    if (av <= 34) {
                        enc.putBit(0, p[8])?;
                        if (av <= 18) {
                            enc.putBit(0, p[9])?;
                            encodeExtraBits(enc, av - 11, CAT3_PROBS[0..])?;
                        } else {
                            enc.putBit(1, p[9])?;
                            encodeExtraBits(enc, av - 19, CAT4_PROBS[0..])?;
                        }
                    } else {
                        enc.putBit(1, p[8])?;
                        if (av <= 66) {
                            enc.putBit(0, p[10])?;
                            encodeExtraBits(enc, av - 35, CAT5_PROBS[0..])?;
                        } else {
                            enc.putBit(1, p[10])?;
                            encodeExtraBits(enc, av - 67, CAT6_PROBS[0..])?;
                        }
                    }
                }
            }
            ctx = 2;
        }
        enc.putBit(if (v < 0) 1 else 0, 128)?;
    }

    if ((last_nz as usize) < 15) {
        const next_band = COEFF_BANDS[(last_nz as usize) + 1];
        enc.putBit(0, DEFAULT_COEFF_PROBS[plane_type][next_band][ctx][0])?;
    }
    return 1;
}

fn dcPredPlane(plane: []const u8, stride: usize, bx: usize, by: usize, size: usize, shift: u5): u8 {
    if (bx == 0 && by == 0) return 128;
    let sum: u32 = 0;
    if (by == 0) {
        let r: usize = 0;
        while (r < size) : (r += 1) {
            sum += plane[(by + r) * stride + (bx - 1)] as u32;
        }
        return ((sum + (@as(u32, 1) << (shift - 1))) >> shift) as u8;
    }
    if (bx == 0) {
        let c: usize = 0;
        while (c < size) : (c += 1) {
            sum += plane[(by - 1) * stride + (bx + c)] as u32;
        }
        return ((sum + (@as(u32, 1) << (shift - 1))) >> shift) as u8;
    }
    let k: usize = 0;
    while (k < size) : (k += 1) {
        sum += plane[(by - 1) * stride + (bx + k)] as u32;
        sum += plane[(by + k) * stride + (bx - 1)] as u32;
    }
    return ((sum + (size as u32)) >> (shift + 1)) as u8;
}

fn appendU32LE(out: *OwnedBytes, v: u32): void ! WebpError {
    const bytes: [4]u8 = [
        (v & 0xFF) as u8,
        ((v >> 8) & 0xFF) as u8,
        ((v >> 16) & 0xFF) as u8,
        ((v >> 24) & 0xFF) as u8,
    ];
    out.appendSlice(bytes[0..4]) catch return WebpError.OutOfMemory;
}

/// Encodes RGBA8 pixels into a standards-compliant RFC 6386 VP8 lossy WebP (`RIFF`/`WEBP`/`VP8 `) stream.
pub fn webpEncodeLossyVp8(
    allocator: std.mem.Allocator,
    rgba: []const u8,
    width: u32,
    height: u32,
    quality: u8,
): ([]u8) ! WebpError {
    if (width == 0 || height == 0) return WebpError.InvalidDimensions;
    if (width > VP8_MAX_DIM || height > VP8_MAX_DIM) return WebpError.DimensionTooLarge;
    const expected_len: u64 = (width as u64) * (height as u64) * 4;
    if (expected_len != (rgba.len as u64)) return WebpError.InvalidBufferLength;

    const w: usize = width as usize;
    const h: usize = height as usize;
    const mb_w: usize = (w + 15) / 16;
    const mb_h: usize = (h + 15) / 16;
    const y_stride: usize = mb_w * 16;
    const y_h: usize = mb_h * 16;
    const uv_stride: usize = mb_w * 8;
    const uv_h: usize = mb_h * 8;

    // Allocate padded Y, U, V source planes and reconstruction planes
    let y_src = unsafe { allocator.alloc(u8, y_stride * y_h) catch return WebpError.OutOfMemory };
    defer unsafe { allocator.free(y_src); }
    let u_src = unsafe { allocator.alloc(u8, uv_stride * uv_h) catch return WebpError.OutOfMemory };
    defer unsafe { allocator.free(u_src); }
    let v_src = unsafe { allocator.alloc(u8, uv_stride * uv_h) catch return WebpError.OutOfMemory };
    defer unsafe { allocator.free(v_src); }

    let y_rec = unsafe { allocator.alloc(u8, y_stride * y_h) catch return WebpError.OutOfMemory };
    defer unsafe { allocator.free(y_rec); }
    let u_rec = unsafe { allocator.alloc(u8, uv_stride * uv_h) catch return WebpError.OutOfMemory };
    defer unsafe { allocator.free(u_rec); }
    let v_rec = unsafe { allocator.alloc(u8, uv_stride * uv_h) catch return WebpError.OutOfMemory };
    defer unsafe { allocator.free(v_rec); }

    // Convert RGBA8 -> BT.601 YUV420 (with edge clamping for macroblock padding)
    let py: usize = 0;
    while (py < y_h) : (py += 1) {
        const sy = if (py < h) py else (h - 1);
        let px: usize = 0;
        while (px < y_stride) : (px += 1) {
            const sx = if (px < w) px else (w - 1);
            const off = (sy * w + sx) * 4;
            const r: i32 = rgba[off] as i32;
            const g: i32 = rgba[off + 1] as i32;
            const b: i32 = rgba[off + 2] as i32;
            const y_val = ((66 * r + 129 * g + 25 * b + 128) >> 8) + 16;
            y_src[py * y_stride + px] = clampU8(y_val);
        }
    }
    let cy: usize = 0;
    while (cy < uv_h) : (cy += 1) {
        let cx: usize = 0;
        while (cx < uv_stride) : (cx += 1) {
            let r_sum: i32 = 0;
            let g_sum: i32 = 0;
            let b_sum: i32 = 0;
            let dy: usize = 0;
            while (dy < 2) : (dy += 1) {
                const sy = if (cy * 2 + dy < h) (cy * 2 + dy) else (h - 1);
                let dx: usize = 0;
                while (dx < 2) : (dx += 1) {
                    const sx = if (cx * 2 + dx < w) (cx * 2 + dx) else (w - 1);
                    const off = (sy * w + sx) * 4;
                    r_sum += rgba[off] as i32;
                    g_sum += rgba[off + 1] as i32;
                    b_sum += rgba[off + 2] as i32;
                }
            }
            const r = (r_sum + 2) >> 2;
            const g = (g_sum + 2) >> 2;
            const b = (b_sum + 2) >> 2;
            const u_val = ((-38 * r - 74 * g + 112 * b + 128) >> 8) + 128;
            const v_val = ((112 * r - 94 * g - 18 * b + 128) >> 8) + 128;
            u_src[cy * uv_stride + cx] = clampU8(u_val);
            v_src[cy * uv_stride + cx] = clampU8(v_val);
        }
    }

    // Map quality (0..99) -> VP8 base quantizer index y_ac_qi (0..127)
    const q_clamped: u32 = if (quality > 99) 99 else (quality as u32);
    const qi: usize = (((100 - q_clamped) * 127) / 100) as usize;
    const y_ac_q: i32 = AC_QLOOKUP[qi];
    const y2_dc_q: i32 = DC_QLOOKUP[qi] * 2;
    const y2_ac_q_raw: i32 = @divTrunc(AC_QLOOKUP[qi] * 155, 100);
    const y2_ac_q: i32 = if (y2_ac_q_raw < 8) 8 else y2_ac_q_raw;
    const uv_dc_q: i32 = if (DC_QLOOKUP[qi] > 132) 132 else DC_QLOOKUP[qi];
    const uv_ac_q: i32 = AC_QLOOKUP[qi];

    // Partition 0: Frame header + MB prediction modes (all 16x16 DC_PRED / 8x8 DC_PRED)
    let p0 = Vp8BoolEncoder.init(allocator);
    defer p0.deinit();

    // Keyframe color space (0) + clamping (0) + segmentation_enabled (0)
    p0.putBit(0, 128)?;
    p0.putBit(0, 128)?;
    p0.putBit(0, 128)?;

    // Loop filter: simple=0, level=0 (6 bits), sharpness=0 (3 bits), lf_delta_enabled=0
    p0.putBit(0, 128)?;
    p0.putLiteral(0, 6)?;
    p0.putLiteral(0, 3)?;
    p0.putBit(0, 128)?;

    // log2_nbr_of_dct_partitions = 0 (2 bits -> 1 token partition)
    p0.putLiteral(0, 2)?;

    // Quantization: y_ac_qi (7 bits) + 5 zero delta flags
    p0.putLiteral(qi as u32, 7)?;
    p0.putBit(0, 128)?;
    p0.putBit(0, 128)?;
    p0.putBit(0, 128)?;
    p0.putBit(0, 128)?;
    p0.putBit(0, 128)?;

    // refresh_entropy_probs = 0
    p0.putBit(0, 128)?;

    // Token probability updates: all 0 (use default probabilities)
    let ti: usize = 0;
    while (ti < 4) : (ti += 1) {
        let bi: usize = 0;
        while (bi < 8) : (bi += 1) {
            let ci: usize = 0;
            while (ci < 3) : (ci += 1) {
                let pi: usize = 0;
                while (pi < 11) : (pi += 1) {
                    p0.putBit(0, COEFF_UPDATE_PROBS[ti][bi][ci][pi])?;
                }
            }
        }
    }

    // mb_no_skip_coeff = 0
    p0.putBit(0, 128)?;

    // Macroblock prediction modes: DC_PRED for both Y (16x16) and UV (8x8)
    let total_mbs: usize = mb_w * mb_h;
    let mbi: usize = 0;
    while (mbi < total_mbs) : (mbi += 1) {
        // kf_ymode_tree: DC_PRED -> bit 1 (prob 145), bit 0 (prob 156), bit 0 (prob 163)
        p0.putBit(1, 145)?;
        p0.putBit(0, 156)?;
        p0.putBit(0, 163)?;
        // kf_uv_mode_tree: DC_PRED -> bit 0 (prob 142)
        p0.putBit(0, 142)?;
    }
    p0.flush()?;

    // Partition 1: DCT residual tokens
    let p1 = Vp8BoolEncoder.init(allocator);
    defer p1.deinit();

    // Non-zero context tracking across macroblocks
    let above_y2_nz = unsafe { allocator.alloc(u8, mb_w) catch return WebpError.OutOfMemory };
    defer unsafe { allocator.free(above_y2_nz); }
    let above_y_nz = unsafe { allocator.alloc(u8, mb_w * 4) catch return WebpError.OutOfMemory };
    defer unsafe { allocator.free(above_y_nz); }
    let above_u_nz = unsafe { allocator.alloc(u8, mb_w * 2) catch return WebpError.OutOfMemory };
    defer unsafe { allocator.free(above_u_nz); }
    let above_v_nz = unsafe { allocator.alloc(u8, mb_w * 2) catch return WebpError.OutOfMemory };
    defer unsafe { allocator.free(above_v_nz); }
    @memset(above_y2_nz, 0);
    @memset(above_y_nz, 0);
    @memset(above_u_nz, 0);
    @memset(above_v_nz, 0);

    let mby: usize = 0;
    while (mby < mb_h) : (mby += 1) {
        let left_y2_nz: u8 = 0;
        let left_y_nz: [4]u8 = [0, 0, 0, 0];
        let left_u_nz: [2]u8 = [0, 0];
        let left_v_nz: [2]u8 = [0, 0];

        let mbx: usize = 0;
        while (mbx < mb_w) : (mbx += 1) {
            // --- Y plane (16x16 DC_PRED) ---
            const y_pred = dcPredPlane(y_rec, y_stride, mbx * 16, mby * 16, 16, 4);
            let y_dcts: [16][16]i32 = undefined;
            let y2_in: [16]i32 = [0; 16];

            let sby: usize = 0;
            while (sby < 4) : (sby += 1) {
                let sbx: usize = 0;
                while (sbx < 4) : (sbx += 1) {
                    const bidx = sby * 4 + sbx;
                    let diff: [16]i32 = [0; 16];
                    let r: usize = 0;
                    while (r < 4) : (r += 1) {
                        let c: usize = 0;
                        while (c < 4) : (c += 1) {
                            const sy = mby * 16 + sby * 4 + r;
                            const sx = mbx * 16 + sbx * 4 + c;
                            diff[r * 4 + c] = (y_src[sy * y_stride + sx] as i32) - (y_pred as i32);
                        }
                    }
                    fdct4x4(&diff, &y_dcts[bidx]);
                    y2_in[bidx] = y_dcts[bidx][0];
                }
            }

            // Y2 WHT + quantize + encode + inverse WHT
            let y2_wht: [16]i32 = [0; 16];
            fwht4x4(&y2_in, &y2_wht);
            let y2_q: [16]i32 = [0; 16];
            let y2_dq: [16]i32 = [0; 16];
            let k: usize = 0;
            while (k < 16) : (k += 1) {
                const qstep = if (k == 0) y2_dc_q else y2_ac_q;
                y2_q[k] = quantizeCoeff(y2_wht[k], qstep);
                y2_dq[k] = y2_q[k] * qstep;
            }
            const y2_ctx: usize = (above_y2_nz[mbx] as usize) + (left_y2_nz as usize);
            const y2_nz = encodeBlock(&p1, &y2_q, 1, 0, y2_ctx)?;
            above_y2_nz[mbx] = y2_nz;
            left_y2_nz = y2_nz;

            let y2_rec_dc: [16]i32 = [0; 16];
            iwht4x4(&y2_dq, &y2_rec_dc);

            // 16 Y AC blocks: quantize + encode + reconstruct
            sby = 0;
            while (sby < 4) : (sby += 1) {
                let sbx: usize = 0;
                while (sbx < 4) : (sbx += 1) {
                    const bidx = sby * 4 + sbx;
                    let yq: [16]i32 = [0; 16];
                    let ydq: [16]i32 = [0; 16];
                    ydq[0] = y2_rec_dc[bidx];
                    k = 1;
                    while (k < 16) : (k += 1) {
                        yq[k] = quantizeCoeff(y_dcts[bidx][k], y_ac_q);
                        ydq[k] = yq[k] * y_ac_q;
                    }
                    const y_ctx: usize = (above_y_nz[mbx * 4 + sbx] as usize) + (left_y_nz[sby] as usize);
                    const y_nz = encodeBlock(&p1, &yq, 0, 1, y_ctx)?;
                    above_y_nz[mbx * 4 + sbx] = y_nz;
                    left_y_nz[sby] = y_nz;

                    let idct_out: [16]i32 = [0; 16];
                    idct4x4(&ydq, &idct_out);
                    let r: usize = 0;
                    while (r < 4) : (r += 1) {
                        let c: usize = 0;
                        while (c < 4) : (c += 1) {
                            const sy = mby * 16 + sby * 4 + r;
                            const sx = mbx * 16 + sbx * 4 + c;
                            y_rec[sy * y_stride + sx] = clampU8((y_pred as i32) + idct_out[r * 4 + c]);
                        }
                    }
                }
            }

            // --- U plane (8x8 DC_PRED) ---
            const u_pred = dcPredPlane(u_rec, uv_stride, mbx * 8, mby * 8, 8, 3);
            let uby: usize = 0;
            while (uby < 2) : (uby += 1) {
                let ubx: usize = 0;
                while (ubx < 2) : (ubx += 1) {
                    let diff: [16]i32 = [0; 16];
                    let r: usize = 0;
                    while (r < 4) : (r += 1) {
                        let c: usize = 0;
                        while (c < 4) : (c += 1) {
                            const sy = mby * 8 + uby * 4 + r;
                            const sx = mbx * 8 + ubx * 4 + c;
                            diff[r * 4 + c] = (u_src[sy * uv_stride + sx] as i32) - (u_pred as i32);
                        }
                    }
                    let dct_out: [16]i32 = [0; 16];
                    fdct4x4(&diff, &dct_out);
                    let uq: [16]i32 = [0; 16];
                    let udq: [16]i32 = [0; 16];
                    k = 0;
                    while (k < 16) : (k += 1) {
                        const qstep = if (k == 0) uv_dc_q else uv_ac_q;
                        uq[k] = quantizeCoeff(dct_out[k], qstep);
                        udq[k] = uq[k] * qstep;
                    }
                    const u_ctx: usize = (above_u_nz[mbx * 2 + ubx] as usize) + (left_u_nz[uby] as usize);
                    const u_nz = encodeBlock(&p1, &uq, 2, 0, u_ctx)?;
                    above_u_nz[mbx * 2 + ubx] = u_nz;
                    left_u_nz[uby] = u_nz;

                    let idct_out: [16]i32 = [0; 16];
                    idct4x4(&udq, &idct_out);
                    r = 0;
                    while (r < 4) : (r += 1) {
                        let c: usize = 0;
                        while (c < 4) : (c += 1) {
                            const sy = mby * 8 + uby * 4 + r;
                            const sx = mbx * 8 + ubx * 4 + c;
                            u_rec[sy * uv_stride + sx] = clampU8((u_pred as i32) + idct_out[r * 4 + c]);
                        }
                    }
                }
            }

            // --- V plane (8x8 DC_PRED) ---
            const v_pred = dcPredPlane(v_rec, uv_stride, mbx * 8, mby * 8, 8, 3);
            let vby: usize = 0;
            while (vby < 2) : (vby += 1) {
                let vbx: usize = 0;
                while (vbx < 2) : (vbx += 1) {
                    let diff: [16]i32 = [0; 16];
                    let r: usize = 0;
                    while (r < 4) : (r += 1) {
                        let c: usize = 0;
                        while (c < 4) : (c += 1) {
                            const sy = mby * 8 + vby * 4 + r;
                            const sx = mbx * 8 + vbx * 4 + c;
                            diff[r * 4 + c] = (v_src[sy * uv_stride + sx] as i32) - (v_pred as i32);
                        }
                    }
                    let dct_out: [16]i32 = [0; 16];
                    fdct4x4(&diff, &dct_out);
                    let vq: [16]i32 = [0; 16];
                    let vdq: [16]i32 = [0; 16];
                    k = 0;
                    while (k < 16) : (k += 1) {
                        const qstep = if (k == 0) uv_dc_q else uv_ac_q;
                        vq[k] = quantizeCoeff(dct_out[k], qstep);
                        vdq[k] = vq[k] * qstep;
                    }
                    const v_ctx: usize = (above_v_nz[mbx * 2 + vbx] as usize) + (left_v_nz[vby] as usize);
                    const v_nz = encodeBlock(&p1, &vq, 2, 0, v_ctx)?;
                    above_v_nz[mbx * 2 + vbx] = v_nz;
                    left_v_nz[vby] = v_nz;

                    let idct_out: [16]i32 = [0; 16];
                    idct4x4(&vdq, &idct_out);
                    r = 0;
                    while (r < 4) : (r += 1) {
                        let c: usize = 0;
                        while (c < 4) : (c += 1) {
                            const sy = mby * 8 + vby * 4 + r;
                            const sx = mbx * 8 + vbx * 4 + c;
                            v_rec[sy * uv_stride + sx] = clampU8((v_pred as i32) + idct_out[r * 4 + c]);
                        }
                    }
                }
            }
        }
    }
    p1.flush()?;

    // Assemble RIFF / WEBP / "VP8 " container
    const p0_len: u32 = p0.out.length() as u32;
    const vp8_len: u32 = 10 + p0_len + (p1.out.length() as u32);
    const pad: u32 = vp8_len & 1;
    const riff_size: u32 = 4 + 8 + vp8_len + pad;

    let out = OwnedBytes.init(allocator);
    errdefer out.deinit();
    out.reserve((riff_size + 8) as usize) catch return WebpError.OutOfMemory;

    out.appendSlice("RIFF") catch return WebpError.OutOfMemory;
    appendU32LE(&out, riff_size)?;
    out.appendSlice("WEBP") catch return WebpError.OutOfMemory;
    out.appendSlice("VP8 ") catch return WebpError.OutOfMemory;
    appendU32LE(&out, vp8_len)?;

    // 10-byte VP8 uncompressed frame header
    const frame_tag: u32 = (p0_len << 5) | (1 << 4); // keyframe=0, version=0, show_frame=1
    const hdr: [10]u8 = [
        (frame_tag & 0xFF) as u8,
        ((frame_tag >> 8) & 0xFF) as u8,
        ((frame_tag >> 16) & 0xFF) as u8,
        0x9D,
        0x01,
        0x2A,
        (width & 0xFF) as u8,
        ((width >> 8) & 0x3F) as u8,
        (height & 0xFF) as u8,
        ((height >> 8) & 0x3F) as u8,
    ];
    out.appendSlice(hdr[0..10]) catch return WebpError.OutOfMemory;
    out.appendSlice(p0.out.asSlice()) catch return WebpError.OutOfMemory;
    out.appendSlice(p1.out.asSlice()) catch return WebpError.OutOfMemory;
    if (pad != 0) {
        out.appendByte(0) catch return WebpError.OutOfMemory;
    }

    return out.toOwnedSlice() catch return WebpError.OutOfMemory;
}
