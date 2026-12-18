// Source: crates.io/qoi@0.4.1 (https://github.com/aldanor/qoi-rust, MIT/Apache-2.0) | Upstream LOC: 1323 -> CP LOC: 1425 (107.7%)
//
// Fast encoder/decoder for the QOI (Quite Okay Image) format, implemented in pure CP.
//
// Compliant with the QOI format specification (https://qoiformat.org/qoi-specification.pdf).
// Ported 1:1 from `qoi` (`consts.rs`, `error.rs`, `types.rs`, `header.rs`,
// `pixel.rs`, `encode.rs`, `decode.rs`, `utils.rs`).
//
// Supports:
// - `Header`, `Channels` (RGB=3 / RGBA=4), `ColorSpace` (sRGB=0 / Linear=1)
// - `Encoder`, `encodeMaxLen`, `encodeToBuf`, `encodeToVec`
// - `Decoder`, `decodeHeader`, `decodeToBuf`, `decodeToVec`
// - Cross-channel decoding (RGB -> RGBA with alpha=255, RGBA -> RGB ignoring alpha)
// - Full validation of magic bytes, dimensions (<= 400Mp), channel count, color space,
//   buffer bounds, and 8-byte end-of-stream padding marker.

import { CpVec } from "cap:col";

// ============================================================================
// Constants (mirrors `src/consts.rs`)
// ============================================================================

/// QOI chunk tag: 6-bit index into the 64-pixel running color array (`00xxxxxx`).
pub const QOI_OP_INDEX: u8 = 0x00;

/// QOI chunk tag: small RGB difference (`01xxxxxx`).
pub const QOI_OP_DIFF: u8 = 0x40;

/// QOI chunk tag: medium luma-based RGB difference (`10xxxxxx`).
pub const QOI_OP_LUMA: u8 = 0x80;

/// QOI chunk tag: run-length encoding of the previous pixel (`11xxxxxx`).
pub const QOI_OP_RUN: u8 = 0xc0;

/// QOI chunk tag: full 24-bit RGB literal (`11111110`).
pub const QOI_OP_RGB: u8 = 0xfe;

/// QOI chunk tag: full 32-bit RGBA literal (`11111111`).
pub const QOI_OP_RGBA: u8 = 0xff;

/// Bitmask for extracting the 2-bit chunk opcode (`11000000`).
pub const QOI_MASK_2: u8 = 0xc0;

/// Inclusive upper bound for `QOI_OP_INDEX` tag bytes (`0x3f`).
pub const QOI_OP_INDEX_END: u8 = 0x3f;

/// Inclusive upper bound for `QOI_OP_DIFF` tag bytes (`0x7f`).
pub const QOI_OP_DIFF_END: u8 = 0x7f;

/// Inclusive upper bound for `QOI_OP_LUMA` tag bytes (`0xbf`).
pub const QOI_OP_LUMA_END: u8 = 0xbf;

/// Inclusive upper bound for `QOI_OP_RUN` tag bytes (`0xfd`; `0xfe`/`0xff` are RGB/RGBA).
pub const QOI_OP_RUN_END: u8 = 0xfd;

/// Fixed byte length of the QOI file header (`"qoif"` + u32 width + u32 height + u8 channels + u8 colorspace).
pub const QOI_HEADER_SIZE: usize = 14;

/// Byte length of the QOI end-of-stream padding marker (7 zero bytes + `0x01`).
pub const QOI_PADDING_SIZE: usize = 8;

/// Big-endian 32-bit magic number for `"qoif"` (`0x716f6966`).
pub const QOI_MAGIC: u32 = 0x716f6966;

/// Maximum number of pixels supported by QOI (400 megapixels = 400,000,000).
pub const QOI_PIXELS_MAX: usize = 400000000;

/// Maximum run length encodable in a single `QOI_OP_RUN` chunk (1..=62).
pub const QOI_MAX_RUN: u8 = 62;

/// Number of entries in the QOI running pixel hash table.
pub const QOI_INDEX_SIZE: usize = 64;

// ============================================================================
// Error Types (mirrors `src/error.rs`)
// ============================================================================

/// Discriminant for errors that can occur during QOI encoding or decoding.
pub enum QoiErrorKind {
    /// No error (operation succeeded).
    None,
    /// Leading 4 magic bytes do not match `"qoif"` when decoding.
    InvalidMagic,
    /// Invalid number of channels: expected 3 (RGB) or 4 (RGBA).
    InvalidChannels,
    /// Invalid color space: expected 0 (sRGB) or 1 (Linear).
    InvalidColorSpace,
    /// Invalid image dimensions: cannot be zero or exceed 400Mp.
    InvalidImageDimensions,
    /// Image dimensions are inconsistent with pixel buffer length.
    InvalidImageLength,
    /// Output buffer is too small to fit encoded or decoded image data.
    OutputBufferTooSmall,
    /// Input buffer ended unexpectedly before decoding completed.
    UnexpectedBufferEnd,
    /// Invalid stream end marker encountered when decoding (expected 7x 0x00 + 0x01).
    InvalidPadding,
    /// Generic I/O error from a wrapped reader or writer.
    IoError,
}

/// Detailed error payload for QOI encoding and decoding operations.
///
/// Mirrors `qoi::Error`.
pub struct QoiError {
    pub kind: QoiErrorKind = QoiErrorKind.None;
    pub magic: u32 = 0;
    pub channels: u8 = 0;
    pub colorspace: u8 = 0;
    pub width: u32 = 0;
    pub height: u32 = 0;
    pub size: usize = 0;
    pub required: usize = 0;
    pub message: string = "";

    /// Constructs a non-error (success) status.
    pub static fn ok(): QoiError {
        return QoiError {
            kind: QoiErrorKind.None,
            magic: 0,
            channels: 0,
            colorspace: 0,
            width: 0,
            height: 0,
            size: 0,
            required: 0,
            message: "",
        };
    }

    /// Constructs `InvalidMagic { magic }`.
    pub static fn invalidMagic(magic: u32): QoiError {
        return QoiError {
            kind: QoiErrorKind.InvalidMagic,
            magic: magic,
            channels: 0,
            colorspace: 0,
            width: 0,
            height: 0,
            size: 0,
            required: 0,
            message: "invalid magic: expected 'qoif'",
        };
    }

    /// Constructs `InvalidChannels { channels }`.
    pub static fn invalidChannels(channels: u8): QoiError {
        return QoiError {
            kind: QoiErrorKind.InvalidChannels,
            magic: 0,
            channels: channels,
            colorspace: 0,
            width: 0,
            height: 0,
            size: 0,
            required: 0,
            message: "invalid number of channels: expected 3 or 4",
        };
    }

    /// Constructs `InvalidColorSpace { colorspace }`.
    pub static fn invalidColorSpace(colorspace: u8): QoiError {
        return QoiError {
            kind: QoiErrorKind.InvalidColorSpace,
            magic: 0,
            channels: 0,
            colorspace: colorspace,
            width: 0,
            height: 0,
            size: 0,
            required: 0,
            message: "invalid color space: expected 0 or 1",
        };
    }

    /// Constructs `InvalidImageDimensions { width, height }`.
    pub static fn invalidImageDimensions(width: u32, height: u32): QoiError {
        return QoiError {
            kind: QoiErrorKind.InvalidImageDimensions,
            magic: 0,
            channels: 0,
            colorspace: 0,
            width: width,
            height: height,
            size: 0,
            required: 0,
            message: "invalid image dimensions: must be non-zero and <= 400Mp",
        };
    }

    /// Constructs `InvalidImageLength { size, width, height }`.
    pub static fn invalidImageLength(size: usize, width: u32, height: u32): QoiError {
        return QoiError {
            kind: QoiErrorKind.InvalidImageLength,
            magic: 0,
            channels: 0,
            colorspace: 0,
            width: width,
            height: height,
            size: size,
            required: 0,
            message: "invalid image length for given dimensions",
        };
    }

    /// Constructs `OutputBufferTooSmall { size, required }`.
    pub static fn outputBufferTooSmall(size: usize, required: usize): QoiError {
        return QoiError {
            kind: QoiErrorKind.OutputBufferTooSmall,
            magic: 0,
            channels: 0,
            colorspace: 0,
            width: 0,
            height: 0,
            size: size,
            required: required,
            message: "output buffer size too small",
        };
    }

    /// Constructs `UnexpectedBufferEnd`.
    pub static fn unexpectedBufferEnd(): QoiError {
        return QoiError {
            kind: QoiErrorKind.UnexpectedBufferEnd,
            magic: 0,
            channels: 0,
            colorspace: 0,
            width: 0,
            height: 0,
            size: 0,
            required: 0,
            message: "unexpected input buffer end while decoding",
        };
    }

    /// Constructs `InvalidPadding`.
    pub static fn invalidPadding(): QoiError {
        return QoiError {
            kind: QoiErrorKind.InvalidPadding,
            magic: 0,
            channels: 0,
            colorspace: 0,
            width: 0,
            height: 0,
            size: 0,
            required: 0,
            message: "invalid padding (stream end marker mismatch)",
        };
    }

    /// Constructs `IoError(msg)`.
    pub static fn ioError(msg: string): QoiError {
        return QoiError {
            kind: QoiErrorKind.IoError,
            magic: 0,
            channels: 0,
            colorspace: 0,
            width: 0,
            height: 0,
            size: 0,
            required: 0,
            message: msg,
        };
    }

    /// Returns `true` if no error occurred.
    pub fn isOk(): bool {
        return _.kind == QoiErrorKind.None;
    }

    /// Returns `true` if an error occurred.
    pub fn isErr(): bool {
        return _.kind != QoiErrorKind.None;
    }

    /// Returns a human-readable description of this error (mirrors `Display for Error`).
    pub fn description(): string {
        if (_.message.len > 0) {
            return _.message;
        }
        return switch (_.kind) {
            QoiErrorKind.None => "ok",
            QoiErrorKind.InvalidMagic => "invalid magic: expected 'qoif'",
            QoiErrorKind.InvalidChannels => "invalid number of channels",
            QoiErrorKind.InvalidColorSpace => "invalid color space (expected 0 or 1)",
            QoiErrorKind.InvalidImageDimensions => "invalid image dimensions",
            QoiErrorKind.InvalidImageLength => "invalid image length",
            QoiErrorKind.OutputBufferTooSmall => "output buffer size too small",
            QoiErrorKind.UnexpectedBufferEnd => "unexpected input buffer end while decoding",
            QoiErrorKind.InvalidPadding => "invalid padding (stream end marker mismatch)",
            QoiErrorKind.IoError => "i/o error",
        };
    }
}

// ============================================================================
// Channels & ColorSpace (mirrors `src/types.rs`)
// ============================================================================

/// Image color space (purely informative; does not affect pixel encoding/decoding).
///
/// Mirrors `qoi::ColorSpace`.
pub enum ColorSpace {
    /// sRGB with linear alpha (`0`).
    Srgb = 0,
    /// All channels are linear (`1`).
    Linear = 1,

    /// Returns `true` if the color space is sRGB with linear alpha.
    pub fn isSrgb(): bool {
        return _ == ColorSpace.Srgb;
    }

    /// Returns `true` if all channels are linear.
    pub fn isLinear(): bool {
        return _ == ColorSpace.Linear;
    }

    /// Converts to an integer (`0` for sRGB, `1` for Linear).
    pub fn asU8(): u8 {
        return switch (_) {
            ColorSpace.Srgb => 0,
            ColorSpace.Linear => 1,
        };
    }

    /// Returns the default color space (`ColorSpace.Srgb`).
    pub static fn default(): ColorSpace {
        return ColorSpace.Srgb;
    }
}

/// Result of parsing a `u8` into `ColorSpace`.
pub struct ColorSpaceResult {
    pub ok: bool = false;
    pub value: ColorSpace = ColorSpace.Srgb;
    pub err: QoiError = QoiError.ok();
}

/// Converts a raw byte (`0` or `1`) into `ColorSpace` (mirrors `TryFrom<u8> for ColorSpace`).
pub fn colorSpaceFromU8(raw: u8): ColorSpaceResult {
    if (raw == 0) {
        return ColorSpaceResult { ok: true, value: ColorSpace.Srgb, err: QoiError.ok() };
    }
    if (raw == 1) {
        return ColorSpaceResult { ok: true, value: ColorSpace.Linear, err: QoiError.ok() };
    }
    return ColorSpaceResult {
        ok: false,
        value: ColorSpace.Srgb,
        err: QoiError.invalidColorSpace(raw),
    };
}

/// Number of 8-bit channels in a pixel.
///
/// Mirrors `qoi::Channels`.
pub enum Channels {
    /// Three 8-bit channels (RGB = `3`).
    Rgb = 3,
    /// Four 8-bit channels (RGBA = `4`).
    Rgba = 4,

    /// Returns `true` if there are 3 channels (RGB).
    pub fn isRgb(): bool {
        return _ == Channels.Rgb;
    }

    /// Returns `true` if there are 4 channels (RGBA).
    pub fn isRgba(): bool {
        return _ == Channels.Rgba;
    }

    /// Converts to an integer (`3` for RGB, `4` for RGBA).
    pub fn asU8(): u8 {
        return switch (_) {
            Channels.Rgb => 3,
            Channels.Rgba => 4,
        };
    }

    /// Returns the default channel count (`Channels.Rgb`).
    pub static fn default(): Channels {
        return Channels.Rgb;
    }
}

/// Result of parsing a `u8` into `Channels`.
pub struct ChannelsResult {
    pub ok: bool = false;
    pub value: Channels = Channels.Rgb;
    pub err: QoiError = QoiError.ok();
}

/// Converts a raw byte (`3` or `4`) into `Channels` (mirrors `TryFrom<u8> for Channels`).
pub fn channelsFromU8(raw: u8): ChannelsResult {
    if (raw == 3) {
        return ChannelsResult { ok: true, value: Channels.Rgb, err: QoiError.ok() };
    }
    if (raw == 4) {
        return ChannelsResult { ok: true, value: Channels.Rgba, err: QoiError.ok() };
    }
    return ChannelsResult {
        ok: false,
        value: Channels.Rgb,
        err: QoiError.invalidChannels(raw),
    };
}

// ============================================================================
// Internal Big-Endian & Arithmetic Utilities (mirrors `src/utils.rs`)
// ============================================================================

/// Saturating multiplication for `usize` preventing overflow on huge dimensions.
fn saturatingMulUsize(a: usize, b: usize): usize {
    if (a == 0 || b == 0) {
        return 0;
    }
    const max_val: usize = 0xFFFFFFFFFFFFFFFF;
    if (a > max_val / b) {
        return max_val;
    }
    return a * b;
}

/// Reads a big-endian `u32` from `data[offset..offset + 4]`.
fn readBeU32(data: []const u8, offset: usize): u32 {
    const b0: u32 = data[offset] as u32;
    const b1: u32 = data[offset + 1] as u32;
    const b2: u32 = data[offset + 2] as u32;
    const b3: u32 = data[offset + 3] as u32;
    return (b0 << 24) | (b1 << 16) | (b2 << 8) | b3;
}

/// Writes a big-endian `u32` into `buf[offset..offset + 4]`.
fn writeBeU32(buf: []u8, offset: usize, val: u32) {
    buf[offset] = ((val >> 24) & 0xff) as u8;
    buf[offset + 1] = ((val >> 16) & 0xff) as u8;
    buf[offset + 2] = ((val >> 8) & 0xff) as u8;
    buf[offset + 3] = (val & 0xff) as u8;
}

/// Checks whether `data[offset..offset + 8]` matches the QOI 8-byte end marker.
fn isValidPadding(data: []const u8, offset: usize): bool {
    if (offset + QOI_PADDING_SIZE > data.len) {
        return false;
    }
    return data[offset] == 0 &&
        data[offset + 1] == 0 &&
        data[offset + 2] == 0 &&
        data[offset + 3] == 0 &&
        data[offset + 4] == 0 &&
        data[offset + 5] == 0 &&
        data[offset + 6] == 0 &&
        data[offset + 7] == 1;
}

/// Writes the 8-byte QOI end-of-stream padding marker into `buf[offset..offset + 8]`.
fn writePadding(buf: []u8, offset: usize) {
    buf[offset] = 0;
    buf[offset + 1] = 0;
    buf[offset + 2] = 0;
    buf[offset + 3] = 0;
    buf[offset + 4] = 0;
    buf[offset + 5] = 0;
    buf[offset + 6] = 0;
    buf[offset + 7] = 1;
}

// ============================================================================
// Header (mirrors `src/header.rs`)
// ============================================================================

/// Result of creating or decoding a `Header`.
pub struct HeaderResult {
    pub ok: bool = false;
    pub value: Header = Header.default();
    pub err: QoiError = QoiError.ok();
}

/// Image header: dimensions, channels, color space.
///
/// A valid image header satisfies:
/// - Both `width` and `height` are non-zero.
/// - Total pixels (`width * height`) is at most `QOI_PIXELS_MAX` (400,000,000).
///
/// Mirrors `qoi::Header`.
pub struct Header {
    /// Image width in pixels.
    pub width: u32 = 1;
    /// Image height in pixels.
    pub height: u32 = 1;
    /// Number of 8-bit channels per pixel.
    pub channels: Channels = Channels.Rgb;
    /// Color space (informative field, does not affect encoding).
    pub colorspace: ColorSpace = ColorSpace.Srgb;

    /// Returns a default 1x1 RGB sRGB header (mirrors `Default for Header`).
    pub static fn default(): Header {
        return Header {
            width: 1,
            height: 1,
            channels: Channels.Rgb,
            colorspace: ColorSpace.Srgb,
        };
    }

    /// Creates a new header and validates image dimensions (`1..=QOI_PIXELS_MAX`).
    ///
    /// Mirrors `Header::try_new`.
    pub static fn tryNew(
        width: u32,
        height: u32,
        channels: Channels,
        colorspace: ColorSpace
    ): HeaderResult {
        const n_pixels = saturatingMulUsize(width as usize, height as usize);
        if (n_pixels == 0 || n_pixels > QOI_PIXELS_MAX) {
            return HeaderResult {
                ok: false,
                value: Header.default(),
                err: QoiError.invalidImageDimensions(width, height),
            };
        }
        return HeaderResult {
            ok: true,
            value: Header {
                width: width,
                height: height,
                channels: channels,
                colorspace: colorspace,
            },
            err: QoiError.ok(),
        };
    }

    /// Returns a copy of this header with modified `channels`.
    pub fn withChannels(channels: Channels): Header {
        return Header {
            width: _.width,
            height: _.height,
            channels: channels,
            colorspace: _.colorspace,
        };
    }

    /// Returns a copy of this header with modified `colorspace`.
    pub fn withColorspace(colorspace: ColorSpace): Header {
        return Header {
            width: _.width,
            height: _.height,
            channels: _.channels,
            colorspace: colorspace,
        };
    }

    /// Serializes this header into `out[0..14]` (14 bytes).
    pub fn encodeInto(out: []u8): bool {
        if (out.len < QOI_HEADER_SIZE) {
            return false;
        }
        writeBeU32(out, 0, QOI_MAGIC);
        writeBeU32(out, 4, _.width);
        writeBeU32(out, 8, _.height);
        out[12] = _.channels.asU8();
        out[13] = _.colorspace.asU8();
        return true;
    }

    /// Serializes this header into a fixed 14-byte array (mirrors `Header::encode`).
    pub fn encode(): [14]u8 {
        let out: [14]u8 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];
        out[0] = 0x71; // 'q'
        out[1] = 0x6f; // 'o'
        out[2] = 0x69; // 'i'
        out[3] = 0x66; // 'f'
        out[4] = ((_.width >> 24) & 0xff) as u8;
        out[5] = ((_.width >> 16) & 0xff) as u8;
        out[6] = ((_.width >> 8) & 0xff) as u8;
        out[7] = (_.width & 0xff) as u8;
        out[8] = ((_.height >> 24) & 0xff) as u8;
        out[9] = ((_.height >> 16) & 0xff) as u8;
        out[10] = ((_.height >> 8) & 0xff) as u8;
        out[11] = (_.height & 0xff) as u8;
        out[12] = _.channels.asU8();
        out[13] = _.colorspace.asU8();
        return out;
    }

    /// Deserializes a QOI header from the first 14 bytes of `data` (mirrors `Header::decode`).
    pub static fn decode(data: []const u8): HeaderResult {
        if (data.len < QOI_HEADER_SIZE) {
            return HeaderResult {
                ok: false,
                value: Header.default(),
                err: QoiError.unexpectedBufferEnd(),
            };
        }
        const magic = readBeU32(data, 0);
        const width = readBeU32(data, 4);
        const height = readBeU32(data, 8);
        const ch_res = channelsFromU8(data[12]);
        if (!ch_res.ok) {
            return HeaderResult {
                ok: false,
                value: Header.default(),
                err: ch_res.err,
            };
        }
        const cs_res = colorSpaceFromU8(data[13]);
        if (!cs_res.ok) {
            return HeaderResult {
                ok: false,
                value: Header.default(),
                err: cs_res.err,
            };
        }
        if (magic != QOI_MAGIC) {
            return HeaderResult {
                ok: false,
                value: Header.default(),
                err: QoiError.invalidMagic(magic),
            };
        }
        return Header.tryNew(width, height, ch_res.value, cs_res.value);
    }

    /// Returns the total number of pixels in the image (`width * height`).
    pub fn nPixels(): usize {
        return saturatingMulUsize(_.width as usize, _.height as usize);
    }

    /// Returns the total number of bytes in the raw pixel array (`nPixels() * channels`).
    pub fn nBytes(): usize {
        return _.nPixels() * (_.channels.asU8() as usize);
    }

    /// Returns the maximum number of bytes the encoded QOI image can occupy.
    pub fn encodeMaxLen(): usize {
        return encodeMaxLenU8(_.width, _.height, _.channels.asU8());
    }

    /// Returns `true` if `self` and `other` have identical header fields.
    pub fn equals(other: Header): bool {
        return _.width == other.width &&
            _.height == other.height &&
            _.channels == other.channels &&
            _.colorspace == other.colorspace;
    }
}

// ============================================================================
// Pixel Representation & Operations (mirrors `src/pixel.rs`)
// ============================================================================

/// 4-channel RGBA pixel value used internally by QOI encoder and decoder.
/// For 3-channel RGB images, `a` is kept at `0xff` (255).
pub struct Pixel {
    pub r: u8 = 0;
    pub g: u8 = 0;
    pub b: u8 = 0;
    pub a: u8 = 0;

    /// Constructs a zeroed pixel `{0, 0, 0, 0}` (initial state of the 64-entry hash table).
    pub static fn zero(): Pixel {
        return Pixel { r: 0, g: 0, b: 0, a: 0 };
    }

    /// Constructs the initial previous pixel `{0, 0, 0, 255}` per QOI specification.
    pub static fn initialPrev(): Pixel {
        return Pixel { r: 0, g: 0, b: 0, a: 0xff };
    }

    /// Constructs a pixel with explicit RGBA components.
    pub static fn fromRgba(r: u8, g: u8, b: u8, a: u8): Pixel {
        return Pixel { r: r, g: g, b: b, a: a };
    }

    /// Constructs an opaque RGB pixel (`a = 0xff`).
    pub static fn fromRgb(r: u8, g: u8, b: u8): Pixel {
        return Pixel { r: r, g: g, b: b, a: 0xff };
    }

    /// Returns a copy of this pixel with alpha replaced by `alpha`.
    pub fn withA(alpha: u8): Pixel {
        return Pixel { r: _.r, g: _.g, b: _.b, a: alpha };
    }

    /// Returns `true` if all 4 RGBA channels match.
    pub fn equals(other: Pixel): bool {
        return _.r == other.r && _.g == other.g && _.b == other.b && _.a == other.a;
    }

    /// Updates RGB channels in-place, preserving alpha.
    pub fn updateRgb(*_, r: u8, g: u8, b: u8) {
        _.r = r;
        _.g = g;
        _.b = b;
    }

    /// Updates all 4 RGBA channels in-place.
    pub fn updateRgba(*_, r: u8, g: u8, b: u8, a: u8) {
        _.r = r;
        _.g = g;
        _.b = b;
        _.a = a;
    }

    /// Applies a `QOI_OP_DIFF` byte (`01 dr dg db`, each 2-bit biased by +2) in-place.
    pub fn updateDiff(*_, b1: u8) {
        _.r = _.r +% ((b1 >> 4) & 0x03) -% 2;
        _.g = _.g +% ((b1 >> 2) & 0x03) -% 2;
        _.b = _.b +% (b1 & 0x03) -% 2;
    }

    /// Applies a 2-byte `QOI_OP_LUMA` chunk (`10 dg(6)`, `dr_dg(4) db_dg(4)`) in-place.
    pub fn updateLuma(*_, b1: u8, b2: u8) {
        const vg: u8 = (b1 & 0x3f) -% 32;
        const vg_8: u8 = vg -% 8;
        const vr: u8 = vg_8 +% ((b2 >> 4) & 0x0f);
        const vb: u8 = vg_8 +% (b2 & 0x0f);
        _.r = _.r +% vr;
        _.g = _.g +% vg;
        _.b = _.b +% vb;
    }

    /// Computes the QOI 6-bit hash index: `(r * 3 + g * 5 + b * 7 + a * 11) % 64`.
    pub fn hashIndex(): u8 {
        const h: u32 = ((_.r as u32) * 3) +
            ((_.g as u32) * 5) +
            ((_.b as u32) * 7) +
            ((_.a as u32) * 11);
        return (h & 63) as u8;
    }

    /// Encodes a single pixel difference relative to `px_prev` into `out[pos..]`.
    /// Returns the new write cursor position after writing 1..=5 bytes.
    pub fn encodeInto(px_prev: Pixel, is_rgba: bool, out: []u8, pos: usize): usize {
        if (!is_rgba || _.a == px_prev.a) {
            const vg: u8 = _.g -% px_prev.g;
            const vg_32: u8 = vg +% 32;
            if ((vg_32 | 63) == 63) {
                const vr: u8 = _.r -% px_prev.r;
                const vb: u8 = _.b -% px_prev.b;
                const vg_r: u8 = vr -% vg;
                const vg_b: u8 = vb -% vg;
                const vr_2: u8 = vr +% 2;
                const vg_2: u8 = vg +% 2;
                const vb_2: u8 = vb +% 2;
                if ((vr_2 | vg_2 | vb_2 | 3) == 3) {
                    out[pos] = QOI_OP_DIFF | (vr_2 << 4) | (vg_2 << 2) | vb_2;
                    return pos + 1;
                }
                const vg_r_8: u8 = vg_r +% 8;
                const vg_b_8: u8 = vg_b +% 8;
                if ((vg_r_8 | vg_b_8 | 15) == 15) {
                    out[pos] = QOI_OP_LUMA | vg_32;
                    out[pos + 1] = (vg_r_8 << 4) | vg_b_8;
                    return pos + 2;
                }
                out[pos] = QOI_OP_RGB;
                out[pos + 1] = _.r;
                out[pos + 2] = _.g;
                out[pos + 3] = _.b;
                return pos + 4;
            }
            out[pos] = QOI_OP_RGB;
            out[pos + 1] = _.r;
            out[pos + 2] = _.g;
            out[pos + 3] = _.b;
            return pos + 4;
        }
        out[pos] = QOI_OP_RGBA;
        out[pos + 1] = _.r;
        out[pos + 2] = _.g;
        out[pos + 3] = _.b;
        out[pos + 4] = _.a;
        return pos + 5;
    }
}

// ============================================================================
// Result Containers for Encode / Decode Operations
// ============================================================================

/// Result of encoding or decoding into a caller-provided byte buffer.
pub struct SizeResult {
    pub ok: bool = false;
    pub size: usize = 0;
    pub err: QoiError = QoiError.ok();
}

/// Result of `encodeToVec` / `Encoder.encodeToVec`.
/// Call `deinit()` to free the owned byte vector.
pub struct EncodeVecResult {
    pub ok: bool = false;
    pub data: CpVec<u8> = CpVec<u8>.new();
    pub err: QoiError = QoiError.ok();

    /// Releases the encoded byte vector.
    pub fn deinit(*_) {
        _.data.deinit();
    }
}

/// Result of `decodeToVec` / `Decoder.decodeToVec`.
/// Call `deinit()` to free the owned decoded pixel vector.
pub struct DecodeVecResult {
    pub ok: bool = false;
    pub header: Header = Header.default();
    pub data: CpVec<u8> = CpVec<u8>.new();
    pub err: QoiError = QoiError.ok();

    /// Releases the decoded pixel byte vector.
    pub fn deinit(*_) {
        _.data.deinit();
    }
}

/// Result of constructing an `Encoder`.
pub struct EncoderResult {
    pub ok: bool = false;
    pub encoder: Encoder = Encoder.empty();
    pub err: QoiError = QoiError.ok();
}

/// Result of constructing a `Decoder`.
pub struct DecoderResult {
    pub ok: bool = false;
    pub decoder: Decoder = Decoder.empty();
    pub err: QoiError = QoiError.ok();
}

// ============================================================================
// Encoder (mirrors `src/encode.rs`)
// ============================================================================

/// Returns the maximum number of bytes an encoded QOI image of dimensions
/// `width x height` and `channels` can occupy (header + worst-case pixels + padding).
///
/// Mirrors `qoi::encode_max_len`.
pub fn encodeMaxLen(width: u32, height: u32, channels: Channels): usize {
    return encodeMaxLenU8(width, height, channels.asU8());
}

/// Variant of `encodeMaxLen` taking a raw channel count (`3` or `4`).
pub fn encodeMaxLenU8(width: u32, height: u32, channels: u8): usize {
    const n_pixels = saturatingMulUsize(width as usize, height as usize);
    return QOI_HEADER_SIZE +
        saturatingMulUsize(n_pixels, channels as usize) +
        n_pixels +
        QOI_PADDING_SIZE;
}

/// Core QOI pixel encoder writing chunks + 8-byte padding into `out[start_pos..]`.
/// Returns total bytes written starting from `start_pos`.
fn encodePixelsInto(
    out: []u8,
    start_pos: usize,
    data: []const u8,
    channels: Channels
): usize {
    const is_rgba = channels == Channels.Rgba;
    const stride: usize = if (is_rgba) 4 else 3;
    const n_pixels: usize = data.len / stride;

    let index: [64]Pixel = [Pixel.zero(); 64];
    let px_prev = Pixel.initialPrev();
    let hash_prev: u8 = px_prev.hashIndex();
    let run: u8 = 0;
    let index_allowed: bool = false;
    let pos: usize = start_pos;

    let i: usize = 0;
    while (i < n_pixels) {
        const off = i * stride;
        const px = if (is_rgba)
            Pixel.fromRgba(data[off], data[off + 1], data[off + 2], data[off + 3])
        else
            Pixel.fromRgb(data[off], data[off + 1], data[off + 2]);

        if (px.equals(px_prev)) {
            run += 1;
            if (run == QOI_MAX_RUN || i == n_pixels - 1) {
                out[pos] = QOI_OP_RUN | (run - 1);
                pos += 1;
                run = 0;
            }
        } else {
            if (run != 0) {
                if (run == 1 && index_allowed) {
                    out[pos] = QOI_OP_INDEX | hash_prev;
                } else {
                    out[pos] = QOI_OP_RUN | (run - 1);
                }
                pos += 1;
                run = 0;
            }
            index_allowed = true;
            hash_prev = px.hashIndex();
            const idx: usize = hash_prev as usize;
            if (index[idx].equals(px)) {
                out[pos] = QOI_OP_INDEX | hash_prev;
                pos += 1;
            } else {
                index[idx] = px;
                pos = px.encodeInto(px_prev, is_rgba, out, pos);
            }
            px_prev = px;
        }
        i += 1;
    }

    writePadding(out, pos);
    pos += QOI_PADDING_SIZE;
    return pos - start_pos;
}

/// Encode QOI images into pre-allocated buffers or newly allocated vectors.
///
/// Mirrors `qoi::Encoder`.
pub struct Encoder {
    pub data: []const u8 = "";
    pub hdr: Header = Header.default();

    /// Internal placeholder constructor for error results.
    pub static fn empty(): Encoder {
        return Encoder { data: "", hdr: Header.default() };
    }

    /// Creates a new encoder from a raw pixel slice and image dimensions.
    ///
    /// The number of channels is inferred automatically (`3` for RGB, `4` for RGBA).
    /// Color space defaults to `ColorSpace.Srgb`.
    ///
    /// Mirrors `Encoder::new`.
    pub static fn tryNew(data: []const u8, width: u32, height: u32): EncoderResult {
        const hdr_res = Header.tryNew(width, height, Channels.Rgb, ColorSpace.Srgb);
        if (!hdr_res.ok) {
            return EncoderResult {
                ok: false,
                encoder: Encoder.empty(),
                err: hdr_res.err,
            };
        }
        const n_pixels = hdr_res.value.nPixels();
        const size = data.len;
        const n_channels = size / n_pixels;
        if (n_pixels * n_channels != size) {
            return EncoderResult {
                ok: false,
                encoder: Encoder.empty(),
                err: QoiError.invalidImageLength(size, width, height),
            };
        }
        const ch_u8: u8 = if (n_channels > 255) 255 else (n_channels as u8);
        const ch_res = channelsFromU8(ch_u8);
        if (!ch_res.ok) {
            return EncoderResult {
                ok: false,
                encoder: Encoder.empty(),
                err: ch_res.err,
            };
        }
        const final_hdr = hdr_res.value.withChannels(ch_res.value);
        return EncoderResult {
            ok: true,
            encoder: Encoder { data: data, hdr: final_hdr },
            err: QoiError.ok(),
        };
    }

    /// Returns a new encoder with modified color space (purely informative header field).
    pub fn withColorspace(colorspace: ColorSpace): Encoder {
        return Encoder {
            data: _.data,
            hdr: _.hdr.withColorspace(colorspace),
        };
    }

    /// Returns the inferred number of channels.
    pub fn channels(): Channels {
        return _.hdr.channels;
    }

    /// Returns the header that will be stored in the encoded image.
    pub fn header(): Header {
        return _.hdr;
    }

    /// Returns the minimum output buffer size guaranteed to hold the encoded image.
    pub fn requiredBufLen(): usize {
        return _.hdr.encodeMaxLen();
    }

    /// Encodes the image into a pre-allocated buffer `buf` and returns bytes written.
    ///
    /// Mirrors `Encoder::encode_to_buf`.
    pub fn encodeToBuf(buf: []u8): SizeResult {
        const size_required = _.requiredBufLen();
        if (buf.len < size_required) {
            return SizeResult {
                ok: false,
                size: 0,
                err: QoiError.outputBufferTooSmall(buf.len, size_required),
            };
        }
        const _hdr_ok = _.hdr.encodeInto(buf);
        const n_written = encodePixelsInto(buf, QOI_HEADER_SIZE, _.data, _.hdr.channels);
        return SizeResult {
            ok: true,
            size: QOI_HEADER_SIZE + n_written,
            err: QoiError.ok(),
        };
    }

    /// Encodes the image into a newly allocated `CpVec<u8>`.
    ///
    /// Mirrors `Encoder::encode_to_vec`.
    pub fn encodeToVec(): EncodeVecResult {
        const max_len = _.requiredBufLen();
        let out = CpVec<u8>.withCapacity(max_len);
        out.reserve(max_len);
        out.len = max_len;
        @memset(out.data[0..max_len], 0);
        const res = _.encodeToBuf(out.asMutSlice());
        if (!res.ok) {
            out.deinit();
            return EncodeVecResult {
                ok: false,
                data: CpVec<u8>.new(),
                err: res.err,
            };
        }
        out.truncate(res.size);
        return EncodeVecResult {
            ok: true,
            data: out,
            err: QoiError.ok(),
        };
    }
}

/// Encode raw pixels into a pre-allocated buffer `buf`.
/// Returns the total number of bytes written.
///
/// Mirrors `qoi::encode_to_buf`.
pub fn encodeToBuf(buf: []u8, data: []const u8, width: u32, height: u32): SizeResult {
    const enc_res = Encoder.tryNew(data, width, height);
    if (!enc_res.ok) {
        return SizeResult { ok: false, size: 0, err: enc_res.err };
    }
    return enc_res.encoder.encodeToBuf(buf);
}

/// Encode raw pixels into a newly allocated `CpVec<u8>`.
///
/// Mirrors `qoi::encode_to_vec`.
pub fn encodeToVec(data: []const u8, width: u32, height: u32): EncodeVecResult {
    const enc_res = Encoder.tryNew(data, width, height);
    if (!enc_res.ok) {
        return EncodeVecResult {
            ok: false,
            data: CpVec<u8>.new(),
            err: enc_res.err,
        };
    }
    return enc_res.encoder.encodeToVec();
}

// ============================================================================
// Decoder (mirrors `src/decode.rs`)
// ============================================================================

/// Core QOI slice decoder supporting all 4 `(dst_channels, src_channels)` combinations:
/// `(3, 3)`, `(3, 4)`, `(4, 3)`, `(4, 4)`.
///
/// Returns the number of input bytes consumed (excluding header, excluding 8-byte padding)
/// on success, or a `QoiError` on truncated input or invalid padding.
fn decodePixelsSlice(
    data: []const u8,
    start_pos: usize,
    out: []u8,
    dst_channels: u8,
    src_channels: u8
): SizeResult {
    if ((dst_channels != 3 && dst_channels != 4) || (src_channels != 3 && src_channels != 4)) {
        return SizeResult {
            ok: false,
            size: 0,
            err: QoiError.invalidChannels(dst_channels),
        };
    }

    const dst_stride: usize = dst_channels as usize;
    const dst_rgba: bool = dst_channels == 4;
    const src_rgba: bool = src_channels == 4;
    const n_pixels: usize = out.len / dst_stride;

    let index: [64]Pixel = [Pixel.zero(); 64];
    let px = Pixel.initialPrev();

    let dpos: usize = start_pos;
    let p_idx: usize = 0;

    while (p_idx < n_pixels) {
        if (dpos >= data.len) {
            return SizeResult {
                ok: false,
                size: 0,
                err: QoiError.unexpectedBufferEnd(),
            };
        }

        const b1 = data[dpos];
        if (b1 <= QOI_OP_INDEX_END) {
            // QOI_OP_INDEX: 00xxxxxx
            const cached = index[b1 as usize];
            px.r = cached.r;
            px.g = cached.g;
            px.b = cached.b;
            if (dst_rgba) {
                px.a = cached.a;
            }
            const o = p_idx * dst_stride;
            out[o] = px.r;
            out[o + 1] = px.g;
            out[o + 2] = px.b;
            if (dst_rgba) {
                out[o + 3] = px.a;
            }
            dpos += 1;
            p_idx += 1;
            continue;
        }

        if (b1 == QOI_OP_RGB) {
            // QOI_OP_RGB: 11111110 r g b
            if (dpos + 4 > data.len) {
                return SizeResult {
                    ok: false,
                    size: 0,
                    err: QoiError.unexpectedBufferEnd(),
                };
            }
            px.updateRgb(data[dpos + 1], data[dpos + 2], data[dpos + 3]);
            dpos += 4;
        } else if (b1 == QOI_OP_RGBA && src_rgba) {
            // QOI_OP_RGBA: 11111111 r g b a
            if (dpos + 5 > data.len) {
                return SizeResult {
                    ok: false,
                    size: 0,
                    err: QoiError.unexpectedBufferEnd(),
                };
            }
            if (dst_rgba) {
                px.updateRgba(data[dpos + 1], data[dpos + 2], data[dpos + 3], data[dpos + 4]);
            } else {
                px.updateRgb(data[dpos + 1], data[dpos + 2], data[dpos + 3]);
            }
            dpos += 5;
        } else if (b1 >= QOI_OP_RUN && b1 <= QOI_OP_RUN_END) {
            // QOI_OP_RUN: 11xxxxxx (run = (b1 & 0x3f) + 1)
            dpos += 1;
            let run_total: usize = ((b1 & 0x3f) as usize) + 1;
            const remaining_px = n_pixels - p_idx;
            if (run_total > remaining_px) {
                run_total = remaining_px;
            }
            let r_i: usize = 0;
            while (r_i < run_total) {
                const o = (p_idx + r_i) * dst_stride;
                out[o] = px.r;
                out[o + 1] = px.g;
                out[o + 2] = px.b;
                if (dst_rgba) {
                    out[o + 3] = px.a;
                }
                r_i += 1;
            }
            p_idx += run_total;
            continue;
        } else if (b1 >= QOI_OP_DIFF && b1 <= QOI_OP_DIFF_END) {
            // QOI_OP_DIFF: 01 dr dg db
            px.updateDiff(b1);
            dpos += 1;
        } else if (b1 >= QOI_OP_LUMA && b1 <= QOI_OP_LUMA_END) {
            // QOI_OP_LUMA: 10 dg, dr_dg db_dg
            if (dpos + 2 > data.len) {
                return SizeResult {
                    ok: false,
                    size: 0,
                    err: QoiError.unexpectedBufferEnd(),
                };
            }
            px.updateLuma(b1, data[dpos + 1]);
            dpos += 2;
        } else {
            // Unrecognized opcode (e.g., QOI_OP_RGBA inside RGB stream): check EOF
            if (data.len - dpos < QOI_PADDING_SIZE) {
                return SizeResult {
                    ok: false,
                    size: 0,
                    err: QoiError.unexpectedBufferEnd(),
                };
            }
        }

        const px_for_index = if (dst_rgba) px else px.withA(0xff);
        index[px_for_index.hashIndex() as usize] = px_for_index;

        const o = p_idx * dst_stride;
        out[o] = px.r;
        out[o + 1] = px.g;
        out[o + 2] = px.b;
        if (dst_rgba) {
            out[o + 3] = px.a;
        }
        p_idx += 1;
    }

    if (data.len - dpos < QOI_PADDING_SIZE) {
        return SizeResult {
            ok: false,
            size: 0,
            err: QoiError.unexpectedBufferEnd(),
        };
    }
    if (!isValidPadding(data, dpos)) {
        return SizeResult {
            ok: false,
            size: 0,
            err: QoiError.invalidPadding(),
        };
    }

    return SizeResult {
        ok: true,
        size: (dpos + QOI_PADDING_SIZE) - start_pos,
        err: QoiError.ok(),
    };
}

/// Decode QOI images from byte slices.
///
/// Mirrors `qoi::Decoder<Bytes>`.
pub struct Decoder {
    pub raw_data: []const u8 = "";
    pub cursor: usize = 0;
    pub hdr: Header = Header.default();
    pub target_channels: Channels = Channels.Rgb;

    /// Internal placeholder constructor for error results.
    pub static fn empty(): Decoder {
        return Decoder {
            raw_data: "",
            cursor: 0,
            hdr: Header.default(),
            target_channels: Channels.Rgb,
        };
    }

    /// Creates a new decoder from a QOI byte slice, decoding and validating the header immediately.
    ///
    /// Mirrors `Decoder::new`.
    pub static fn tryNew(input_data: []const u8): DecoderResult {
        const hdr_res = Header.decode(input_data);
        if (!hdr_res.ok) {
            return DecoderResult {
                ok: false,
                decoder: Decoder.empty(),
                err: hdr_res.err,
            };
        }
        return DecoderResult {
            ok: true,
            decoder: Decoder {
                raw_data: input_data,
                cursor: QOI_HEADER_SIZE,
                hdr: hdr_res.value,
                target_channels: hdr_res.value.channels,
            },
            err: QoiError.ok(),
        };
    }

    /// Returns a new decoder configured to output `channels` (supports RGB <-> RGBA conversion).
    ///
    /// Mirrors `Decoder::with_channels`.
    pub fn withChannels(ch: Channels): Decoder {
        return Decoder {
            raw_data: _.raw_data,
            cursor: _.cursor,
            hdr: _.hdr,
            target_channels: ch,
        };
    }

    /// Returns the number of channels that will be produced in the decoded output.
    pub fn channels(): Channels {
        return _.target_channels;
    }

    /// Returns the decoded image header.
    pub fn header(): Header {
        return _.hdr;
    }

    /// Returns the undecoded tail of the input slice (mirrors `Decoder::data`).
    pub fn data(): []const u8 {
        if (_.cursor >= _.raw_data.len) {
            return "";
        }
        return _.raw_data[_.cursor.._.raw_data.len];
    }

    /// Returns the exact number of bytes required to hold the decoded pixel buffer.
    pub fn requiredBufLen(): usize {
        return saturatingMulUsize(_.hdr.nPixels(), _.target_channels.asU8() as usize);
    }

    /// Decodes the image into a pre-allocated buffer `buf` and returns bytes written.
    ///
    /// Mirrors `Decoder::decode_to_buf`.
    pub fn decodeToBuf(*_, buf: []u8): SizeResult {
        const required = _.requiredBufLen();
        if (buf.len < required) {
            return SizeResult {
                ok: false,
                size: 0,
                err: QoiError.outputBufferTooSmall(buf.len, required),
            };
        }
        const res = decodePixelsSlice(
            _.raw_data,
            _.cursor,
            buf[0..required],
            _.target_channels.asU8(),
            _.hdr.channels.asU8()
        );
        if (!res.ok) {
            return res;
        }
        _.cursor += res.size;
        return SizeResult {
            ok: true,
            size: required,
            err: QoiError.ok(),
        };
    }

    /// Decodes the image into a newly allocated `CpVec<u8>`.
    ///
    /// Mirrors `Decoder::decode_to_vec`.
    pub fn decodeToVec(*_): DecodeVecResult {
        const required = _.requiredBufLen();
        let out = CpVec<u8>.withCapacity(required);
        out.reserve(required);
        out.len = required;
        @memset(out.data[0..required], 0);
        const res = _.decodeToBuf(out.asMutSlice());
        if (!res.ok) {
            out.deinit();
            return DecodeVecResult {
                ok: false,
                header: _.hdr,
                data: CpVec<u8>.new(),
                err: res.err,
            };
        }
        return DecodeVecResult {
            ok: true,
            header: _.hdr,
            data: out,
            err: QoiError.ok(),
        };
    }
}

/// Decode only the 14-byte QOI image header from `data`.
///
/// Mirrors `qoi::decode_header`.
pub fn decodeHeader(data: []const u8): HeaderResult {
    return Header.decode(data);
}

/// Decode a QOI image into a pre-allocated buffer `buf` and return the decoded `Header`.
///
/// Mirrors `qoi::decode_to_buf`.
pub fn decodeToBuf(buf: []u8, data: []const u8): HeaderResult {
    let dec_res = Decoder.tryNew(data);
    if (!dec_res.ok) {
        return HeaderResult {
            ok: false,
            value: Header.default(),
            err: dec_res.err,
        };
    }
    const sz_res = dec_res.decoder.decodeToBuf(buf);
    if (!sz_res.ok) {
        return HeaderResult {
            ok: false,
            value: Header.default(),
            err: sz_res.err,
        };
    }
    return HeaderResult {
        ok: true,
        value: dec_res.decoder.header(),
        err: QoiError.ok(),
    };
}

/// Decode a QOI image into a newly allocated `CpVec<u8>`, returning both `Header` and pixels.
///
/// Mirrors `qoi::decode_to_vec`.
pub fn decodeToVec(data: []const u8): DecodeVecResult {
    let dec_res = Decoder.tryNew(data);
    if (!dec_res.ok) {
        return DecodeVecResult {
            ok: false,
            header: Header.default(),
            data: CpVec<u8>.new(),
            err: dec_res.err,
        };
    }
    return dec_res.decoder.decodeToVec();
}
