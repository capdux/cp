// Source: crates.io/tonic (https://github.com/hyperium/tonic)
// gRPC Metadata value encodings (ASCII & Binary), MetadataKey validation,
// and RFC 4648 Base64 / RFC 3986 Percent-Encoding codecs.

import { Allocator } from "cap:mem";

const FEATURE_TRANSPORT: bool = true;
const FEATURE_SERVER: bool = true;
const FEATURE_CHANNEL: bool = true;
const FEATURE_CODEGEN: bool = true;

/// Standard gRPC content-type header value (`application/grpc`).
pub const GRPC_CONTENT_TYPE: string = "application/grpc";

/// Binary metadata key suffix (`-bin`).
pub const BINARY_KEY_SUFFIX: string = "-bin";

/// Maximum allowed length of a single metadata key in bytes.
pub const MAX_METADATA_KEY_LEN: usize = 256;

/// Maximum allowed length of a single metadata value in bytes.
pub const MAX_METADATA_VALUE_LEN: usize = 65536;

/// Base64 standard alphabet (RFC 4648 Section 4).
pub const BASE64_ENCODE_TABLE: [64]u8 = [
    65, 66, 67, 68, 69, 70, 71, 72, 73, 74, 75, 76, 77, 78, 79, 80,
    81, 82, 83, 84, 85, 86, 87, 88, 89, 90, 97, 98, 99, 100, 101, 102,
    103, 104, 105, 106, 107, 108, 109, 110, 111, 112, 113, 114, 115, 116, 117, 118,
    119, 120, 121, 122, 48, 49, 50, 51, 52, 53, 54, 55, 56, 57, 43, 47,
];

/// Hexadecimal uppercase digit table for percent-encoding.
pub const HEX_UPPER_TABLE: [16]u8 = [
    48, 49, 50, 51, 52, 53, 54, 55, 56, 57, 65, 66, 67, 68, 69, 70,
];

/// A possible error when converting a `MetadataValue` from a string or byte slice.
@[Copy, Clone, Debug, PartialEq, Eq, Hash]
pub struct InvalidMetadataValue {
    pub code: u8,

    /// Creates a new `InvalidMetadataValue` error.
    pub static fn new(): InvalidMetadataValue {
        return InvalidMetadataValue { code: 1 };
    }

    /// Returns a human-readable description of the error.
    pub fn message(): string {
        return "failed to parse metadata value";
    }
}

/// A possible error when converting a `MetadataValue` from a byte slice.
@[Copy, Clone, Debug, PartialEq, Eq, Hash]
pub struct InvalidMetadataValueBytes {
    pub inner: InvalidMetadataValue,

    /// Creates a new `InvalidMetadataValueBytes` error.
    pub static fn new(): InvalidMetadataValueBytes {
        return InvalidMetadataValueBytes { inner: InvalidMetadataValue.new() };
    }

    /// Returns a human-readable description of the error.
    pub fn message(): string {
        return _.inner.message();
    }
}

/// A possible error when converting a `MetadataKey` from another type.
@[Copy, Clone, Debug, PartialEq, Eq, Hash]
pub struct InvalidMetadataKey {
    pub code: u8,

    /// Creates a new `InvalidMetadataKey` error.
    pub static fn new(): InvalidMetadataKey {
        return InvalidMetadataKey { code: 1 };
    }

    /// Returns a default `InvalidMetadataKey`.
    pub static fn default(): InvalidMetadataKey {
        return InvalidMetadataKey { code: 1 };
    }

    /// Returns a human-readable description of the error.
    pub fn message(): string {
        return "invalid gRPC metadata key name";
    }
}

/// A possible error when converting a `MetadataValue` to a UTF-8 string.
@[Copy, Clone, Debug, PartialEq, Eq, Hash]
pub struct ToStrError {
    pub code: u8,

    /// Creates a new `ToStrError`.
    pub static fn new(): ToStrError {
        return ToStrError { code: 1 };
    }

    /// Returns a human-readable description of the error.
    pub fn message(): string {
        return "failed to convert metadata value to an opaque string";
    }
}

/// Sealed trait providing low-level encoding/decoding operations for gRPC metadata values.
pub trait ValueEncodingSealed {
    /// Returns true if the encoded byte slice represents an empty value.
    fn isEmptyEncoded(value: []const u8): bool;

    /// Validates whether raw bytes are legal for this encoding.
    fn isValidEncoded(value: []const u8): bool;

    /// Compares two encoded metadata byte slices for semantic equality.
    fn encodedEquals(a: []const u8, b: []const u8): bool;
}

/// Trait implemented by gRPC metadata value encodings (`Ascii` and `Binary`).
pub trait ValueEncoding {
    /// Returns true if the provided key is valid for this `ValueEncoding` type.
    /// For example, `Ascii.isValidKey("a") == true` and `Ascii.isValidKey("a-bin") == false`.
    fn isValidKey(key: string): bool;

    /// Returns true if this encoding represents binary (`-bin`) metadata.
    fn isBinary(): bool;
}

/// gRPC metadata values can be either ASCII strings or binary. Note that only
/// visible ASCII characters (32..=126) are permitted for ASCII metadata values.
/// Used as a type marker for [`MetadataKey`] and [`MetadataValue`].
@[Copy, Clone, Debug, PartialEq, Eq, Hash]
pub struct Ascii {
    pub tag: u8,

    /// Creates an `Ascii` encoding marker.
    pub static fn marker(): Ascii {
        return Ascii { tag: 0 };
    }

    /// Returns true if the key is a valid ASCII metadata key (does not end with `-bin`).
    pub static fn isValidKey(key: string): bool {
        return !isBinaryKey(key);
    }

    /// Returns true if the ASCII metadata value slice is empty.
    pub static fn isEmpty(value: []const u8): bool {
        return value.len == 0;
    }

    /// Validates whether `value` contains only valid HTTP/2 ASCII header value bytes
    /// (visible ASCII 0x20..=0x7E or HTAB 0x09).
    pub static fn isValidBytes(value: []const u8): bool {
        return isValidAsciiHeaderValue(value);
    }

    /// Compares two ASCII header value slices byte-for-byte.
    pub static fn valuesEqual(a: []const u8, b: []const u8): bool {
        return bytesEqual(a, b);
    }
}

impl ValueEncodingSealed for Ascii {
    fn isEmptyEncoded(value: []const u8): bool {
        return value.len == 0;
    }

    fn isValidEncoded(value: []const u8): bool {
        return isValidAsciiHeaderValue(value);
    }

    fn encodedEquals(a: []const u8, b: []const u8): bool {
        return bytesEqual(a, b);
    }
}

impl ValueEncoding for Ascii {
    fn isValidKey(key: string): bool {
        return !isBinaryKey(key);
    }

    fn isBinary(): bool {
        return false;
    }
}

/// gRPC metadata values can be either ASCII strings or binary.
/// Binary metadata keys must end with `-bin` and their wire values are standard Base64.
/// Used as a type marker for [`MetadataKey`] and [`MetadataValue`].
@[Copy, Clone, Debug, PartialEq, Eq, Hash]
pub struct Binary {
    pub tag: u8,

    /// Creates a `Binary` encoding marker.
    pub static fn marker(): Binary {
        return Binary { tag: 1 };
    }

    /// Returns true if the key ends with `-bin`.
    pub static fn isValidKey(key: string): bool {
        return isBinaryKey(key);
    }

    /// Returns true if the base64-encoded binary value decodes to zero bytes
    /// (i.e. contains only padding `=` characters or is empty).
    pub static fn isEmpty(value: []const u8): bool {
        let i: usize = 0;
        while (i < value.len) {
            if (value[i] != 61) {
                return false;
            }
            i += 1;
        }
        return true;
    }

    /// Validates whether `value` is a syntactically valid Base64 string.
    pub static fn isValidBase64(value: []const u8): bool {
        return isValidBase64Slice(value);
    }

    /// Compares two Base64-encoded binary metadata values ignoring trailing `=` padding.
    pub static fn valuesEqual(a: []const u8, b: []const u8): bool {
        let a_len = a.len;
        while (a_len > 0 && a[a_len - 1] == 61) {
            a_len -= 1;
        }
        let b_len = b.len;
        while (b_len > 0 && b[b_len - 1] == 61) {
            b_len -= 1;
        }
        if (a_len != b_len) {
            return false;
        }
        let i: usize = 0;
        while (i < a_len) {
            if (a[i] != b[i]) {
                return false;
            }
            i += 1;
        }
        return true;
    }
}

impl ValueEncodingSealed for Binary {
    fn isEmptyEncoded(value: []const u8): bool {
        return Binary.isEmpty(value);
    }

    fn isValidEncoded(value: []const u8): bool {
        return isValidBase64Slice(value);
    }

    fn encodedEquals(a: []const u8, b: []const u8): bool {
        return Binary.valuesEqual(a, b);
    }
}

impl ValueEncoding for Binary {
    fn isValidKey(key: string): bool {
        return isBinaryKey(key);
    }

    fn isBinary(): bool {
        return true;
    }
}

/// Checks whether two byte slices have identical length and contents.
pub fn bytesEqual(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) {
        return false;
    }
    let i: usize = 0;
    while (i < a.len) {
        if (a[i] != b[i]) {
            return false;
        }
        i += 1;
    }
    return true;
}

/// Checks whether two byte slices are equal under ASCII case-insensitive comparison.
pub fn bytesEqualIgnoreAsciiCase(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) {
        return false;
    }
    let i: usize = 0;
    while (i < a.len) {
        let ca = a[i];
        let cb = b[i];
        if (ca >= 65 && ca <= 90) {
            ca = ca + 32;
        }
        if (cb >= 65 && cb <= 90) {
            cb = cb + 32;
        }
        if (ca != cb) {
            return false;
        }
        i += 1;
    }
    return true;
}

/// Returns true if byte `b` is a valid HTTP/2 lowercase header name character
/// (`a-z`, `0-9`, `-`, `_`, `.`).
pub fn isValidHeaderNameChar(b: u8): bool {
    if (b >= 97 && b <= 122) {
        return true;
    }
    if (b >= 48 && b <= 57) {
        return true;
    }
    if (b == 45 || b == 95 || b == 46) {
        return true;
    }
    return false;
}

/// Returns true if byte `b` is a valid HTTP header name character (including uppercase ASCII
/// that can be normalized to lowercase).
pub fn isValidHeaderNameInputChar(b: u8): bool {
    if (isValidHeaderNameChar(b)) {
        return true;
    }
    if (b >= 65 && b <= 90) {
        return true;
    }
    return false;
}

/// Returns true if `key` ends with the gRPC binary suffix `"-bin"`.
pub fn isBinaryKey(key: string): bool {
    if (key.len < 4) {
        return false;
    }
    const n = key.len;
    return key[n - 4] == 45
        && (key[n - 3] == 98 || key[n - 3] == 66)
        && (key[n - 2] == 105 || key[n - 2] == 73)
        && (key[n - 1] == 110 || key[n - 1] == 78);
}

/// Returns true if `bytes` ends with `"-bin"` (case-insensitive).
pub fn isBinaryKeyBytes(bytes: []const u8): bool {
    if (bytes.len < 4) {
        return false;
    }
    const n = bytes.len;
    return bytes[n - 4] == 45
        && (bytes[n - 3] == 98 || bytes[n - 3] == 66)
        && (bytes[n - 2] == 105 || bytes[n - 2] == 73)
        && (bytes[n - 1] == 110 || bytes[n - 1] == 78);
}

/// Returns true if `value` contains only valid visible ASCII characters (32..=126) or HTAB (9).
pub fn isValidAsciiHeaderValue(value: []const u8): bool {
    let i: usize = 0;
    while (i < value.len) {
        const b = value[i];
        if (!((b >= 32 && b <= 126) || b == 9)) {
            return false;
        }
        i += 1;
    }
    return true;
}

/// Returns true if `value` is strictly visible ASCII (32..=126) without control chars.
pub fn isStrictVisibleAscii(value: []const u8): bool {
    let i: usize = 0;
    while (i < value.len) {
        const b = value[i];
        if (b < 32 || b > 126) {
            return false;
        }
        i += 1;
    }
    return true;
}

/// Decodes a single Base64 character into its 6-bit value (`0..63`), or `255` if invalid.
pub fn base64DecodeChar(c: u8): u8 {
    if (c >= 65 && c <= 90) {
        return c - 65;
    }
    if (c >= 97 && c <= 122) {
        return c - 97 + 26;
    }
    if (c >= 48 && c <= 57) {
        return c - 48 + 52;
    }
    if (c == 43) {
        return 62;
    }
    if (c == 47) {
        return 63;
    }
    return 255;
}

/// Returns true if `input` is valid standard Base64 (with or without `=` padding).
pub fn isValidBase64Slice(input: []const u8): bool {
    let end = input.len;
    while (end > 0 && input[end - 1] == 61) {
        end -= 1;
    }
    const rem = end % 4;
    if (rem == 1) {
        return false;
    }
    let i: usize = 0;
    while (i < end) {
        if (base64DecodeChar(input[i]) == 255) {
            return false;
        }
        i += 1;
    }
    return true;
}

/// Computes the unpadded Base64 encoded length for `src_len` raw bytes.
pub fn base64EncodedLenNoPad(src_len: usize): usize {
    const full = (src_len / 3) * 4;
    const rem = src_len % 3;
    if (rem == 0) {
        return full;
    }
    if (rem == 1) {
        return full + 2;
    }
    return full + 3;
}

/// Computes the padded Base64 encoded length for `src_len` raw bytes.
pub fn base64EncodedLenPadded(src_len: usize): usize {
    return ((src_len + 2) / 3) * 4;
}

/// Encodes `src` into standard Base64 without padding into `out`.
/// Returns the number of bytes written, or `0` if `out` is too small.
pub fn base64EncodeNoPadInto(src: []const u8, out: []u8): usize {
    const needed = base64EncodedLenNoPad(src.len);
    if (needed > out.len) {
        return 0;
    }
    let si: usize = 0;
    let di: usize = 0;
    while (si + 3 <= src.len) {
        const b0: u32 = src[si] as u32;
        const b1: u32 = src[si + 1] as u32;
        const b2: u32 = src[si + 2] as u32;
        const triple: u32 = (b0 << 16) | (b1 << 8) | b2;
        out[di] = BASE64_ENCODE_TABLE[((triple >> 18) & 63) as usize];
        out[di + 1] = BASE64_ENCODE_TABLE[((triple >> 12) & 63) as usize];
        out[di + 2] = BASE64_ENCODE_TABLE[((triple >> 6) & 63) as usize];
        out[di + 3] = BASE64_ENCODE_TABLE[(triple & 63) as usize];
        si += 3;
        di += 4;
    }
    const rem = src.len - si;
    if (rem == 1) {
        const b0: u32 = src[si] as u32;
        out[di] = BASE64_ENCODE_TABLE[((b0 >> 2) & 63) as usize];
        out[di + 1] = BASE64_ENCODE_TABLE[((b0 & 3) << 4) as usize];
        di += 2;
    } else if (rem == 2) {
        const b0: u32 = src[si] as u32;
        const b1: u32 = src[si + 1] as u32;
        out[di] = BASE64_ENCODE_TABLE[((b0 >> 2) & 63) as usize];
        out[di + 1] = BASE64_ENCODE_TABLE[(((b0 & 3) << 4) | (b1 >> 4)) as usize];
        out[di + 2] = BASE64_ENCODE_TABLE[((b1 & 15) << 2) as usize];
        di += 3;
    }
    return di;
}

/// Decodes standard Base64 (padded or unpadded) from `src` into `out`.
/// Returns the number of decoded bytes, or `-1` on invalid Base64 or insufficient output buffer.
pub fn base64DecodeInto(src: []const u8, out: []u8): i64 {
    let end = src.len;
    while (end > 0 && src[end - 1] == 61) {
        end -= 1;
    }
    const rem = end % 4;
    if (rem == 1) {
        return -1;
    }
    let decoded_len = (end / 4) * 3;
    if (rem == 2) {
        decoded_len += 1;
    } else if (rem == 3) {
        decoded_len += 2;
    }
    if (decoded_len > out.len) {
        return -1;
    }
    let si: usize = 0;
    let di: usize = 0;
    while (si + 4 <= end) {
        const v0 = base64DecodeChar(src[si]);
        const v1 = base64DecodeChar(src[si + 1]);
        const v2 = base64DecodeChar(src[si + 2]);
        const v3 = base64DecodeChar(src[si + 3]);
        if (v0 == 255 || v1 == 255 || v2 == 255 || v3 == 255) {
            return -1;
        }
        const triple: u32 = ((v0 as u32) << 18) | ((v1 as u32) << 12) | ((v2 as u32) << 6) | (v3 as u32);
        out[di] = ((triple >> 16) & 255) as u8;
        out[di + 1] = ((triple >> 8) & 255) as u8;
        out[di + 2] = (triple & 255) as u8;
        si += 4;
        di += 3;
    }
    if (rem == 2) {
        const v0 = base64DecodeChar(src[si]);
        const v1 = base64DecodeChar(src[si + 1]);
        if (v0 == 255 || v1 == 255) {
            return -1;
        }
        out[di] = (((v0 as u32) << 2) | ((v1 as u32) >> 4)) as u8;
        di += 1;
    } else if (rem == 3) {
        const v0 = base64DecodeChar(src[si]);
        const v1 = base64DecodeChar(src[si + 1]);
        const v2 = base64DecodeChar(src[si + 2]);
        if (v0 == 255 || v1 == 255 || v2 == 255) {
            return -1;
        }
        out[di] = (((v0 as u32) << 2) | ((v1 as u32) >> 4)) as u8;
        out[di + 1] = ((((v1 as u32) & 15) << 4) | ((v2 as u32) >> 2)) as u8;
        di += 2;
    }
    return di as i64;
}

/// Returns true if byte `b` must be percent-encoded in a gRPC `grpc-message` header.
/// Matches tonic's `ENCODING_SET`: controls (`< 0x20` or `>= 0x7F`), space, `"`, `#`, `%`, `<`, `>`, `` ` ``, `?`, `{`, `}`.
pub fn needsPercentEncode(b: u8): bool {
    if (b <= 31 || b >= 127) {
        return true;
    }
    if (b == 32 || b == 34 || b == 35 || b == 37 || b == 60 || b == 62 || b == 63 || b == 96 || b == 123 || b == 125) {
        return true;
    }
    return false;
}

/// Percent-encodes `src` for `grpc-message` into `out`.
/// Returns bytes written, or `0` if `out` is too small.
pub fn percentEncodeInto(src: []const u8, out: []u8): usize {
    let di: usize = 0;
    let i: usize = 0;
    while (i < src.len) {
        const b = src[i];
        if (needsPercentEncode(b)) {
            if (di + 3 > out.len) {
                return 0;
            }
            out[di] = 37;
            out[di + 1] = HEX_UPPER_TABLE[((b >> 4) & 15) as usize];
            out[di + 2] = HEX_UPPER_TABLE[(b & 15) as usize];
            di += 3;
        } else {
            if (di + 1 > out.len) {
                return 0;
            }
            out[di] = b;
            di += 1;
        }
        i += 1;
    }
    return di;
}

/// Decodes a single hex digit (`0-9`, `a-f`, `A-F`) into `0..15`, or `255` if invalid.
pub fn hexDigitVal(b: u8): u8 {
    if (b >= 48 && b <= 57) {
        return b - 48;
    }
    if (b >= 65 && b <= 70) {
        return b - 65 + 10;
    }
    if (b >= 97 && b <= 102) {
        return b - 97 + 10;
    }
    return 255;
}

/// Percent-decodes `src` into `out`. Returns bytes written, or `0` if `out` is too small.
pub fn percentDecodeInto(src: []const u8, out: []u8): usize {
    let si: usize = 0;
    let di: usize = 0;
    while (si < src.len) {
        if (di >= out.len) {
            return 0;
        }
        if (src[si] == 37 && si + 2 < src.len) {
            const hi = hexDigitVal(src[si + 1]);
            const lo = hexDigitVal(src[si + 2]);
            if (hi != 255 && lo != 255) {
                out[di] = ((hi << 4) | lo) as u8;
                di += 1;
                si += 3;
                continue;
            }
        }
        out[di] = src[si];
        di += 1;
        si += 1;
    }
    return di;
}

/// Represents a custom metadata field name.
///
/// `MetadataKey` is used as the [`MetadataMap`] key.
/// Keys are normalized to lowercase ASCII per HTTP/2 specifications.
@[Copy, Clone, Debug, PartialEq, Eq, Hash]
pub struct MetadataKey {
    /// Fixed inline buffer storing the normalized lowercase key name.
    pub buf: [256]u8,
    /// Length of the key in bytes.
    pub len: usize,
    /// Whether this key uses binary (`-bin`) encoding.
    pub is_binary: bool,

    /// Converts a slice of bytes to an ASCII `MetadataKey`, normalizing uppercase ASCII to lowercase.
    /// Returns `null` if the key is empty, too long, contains invalid characters, or ends with `-bin`.
    pub static fn fromAsciiBytes(src: []const u8): MetadataKey? {
        if (src.len == 0 || src.len > MAX_METADATA_KEY_LEN) {
            return null;
        }
        if (isBinaryKeyBytes(src)) {
            return null;
        }
        let buf: [256]u8 = [0; 256];
        let i: usize = 0;
        while (i < src.len) {
            let b = src[i];
            if (!isValidHeaderNameInputChar(b)) {
                return null;
            }
            if (b >= 65 && b <= 90) {
                b = b + 32;
            }
            buf[i] = b;
            i += 1;
        }
        return MetadataKey {
            buf: buf,
            len: src.len,
            is_binary: false,
        };
    }

    /// Converts a slice of bytes to a binary `MetadataKey` (must end with `-bin`).
    /// Normalizes uppercase ASCII to lowercase. Returns `null` if invalid.
    pub static fn fromBinaryBytes(src: []const u8): MetadataKey? {
        if (src.len < 5 || src.len > MAX_METADATA_KEY_LEN) {
            return null;
        }
        if (!isBinaryKeyBytes(src)) {
            return null;
        }
        let buf: [256]u8 = [0; 256];
        let i: usize = 0;
        while (i < src.len) {
            let b = src[i];
            if (!isValidHeaderNameInputChar(b)) {
                return null;
            }
            if (b >= 65 && b <= 90) {
                b = b + 32;
            }
            buf[i] = b;
            i += 1;
        }
        return MetadataKey {
            buf: buf,
            len: src.len,
            is_binary: true,
        };
    }

    /// Converts a byte slice to a `MetadataKey`, auto-detecting ASCII vs Binary from `-bin` suffix.
    pub static fn fromBytes(src: []const u8): MetadataKey? {
        if (isBinaryKeyBytes(src)) {
            return MetadataKey.fromBinaryBytes(src);
        }
        return MetadataKey.fromAsciiBytes(src);
    }

    /// Converts a static lowercase string to an ASCII `MetadataKey`.
    pub static fn fromStaticAscii(src: string): MetadataKey? {
        if (src.len == 0 || src.len > MAX_METADATA_KEY_LEN || isBinaryKey(src)) {
            return null;
        }
        let buf: [256]u8 = [0; 256];
        let i: usize = 0;
        while (i < src.len) {
            const b = src[i];
            if (!isValidHeaderNameChar(b)) {
                return null;
            }
            buf[i] = b;
            i += 1;
        }
        return MetadataKey {
            buf: buf,
            len: src.len,
            is_binary: false,
        };
    }

    /// Converts a static lowercase string to a Binary `MetadataKey`.
    pub static fn fromStaticBinary(src: string): MetadataKey? {
        if (src.len < 5 || src.len > MAX_METADATA_KEY_LEN || !isBinaryKey(src)) {
            return null;
        }
        let buf: [256]u8 = [0; 256];
        let i: usize = 0;
        while (i < src.len) {
            const b = src[i];
            if (!isValidHeaderNameChar(b)) {
                return null;
            }
            buf[i] = b;
            i += 1;
        }
        return MetadataKey {
            buf: buf,
            len: src.len,
            is_binary: true,
        };
    }

    /// Converts a string to a `MetadataKey`, auto-detecting ASCII vs Binary.
    pub static fn fromStr(src: string): MetadataKey? {
        return MetadataKey.fromBytes(src);
    }

    /// Returns a slice representation of the normalized lowercase metadata key.
    pub fn asBytes(): []const u8 {
        return _.buf[0.._.len];
    }

    /// Returns a string representation of the normalized lowercase metadata key.
    pub fn asStr(): string {
        return _.buf[0.._.len];
    }

    /// Returns the length of the metadata key in bytes.
    pub fn length(): usize {
        return _.len;
    }

    /// Returns true if this key is empty.
    pub fn isEmpty(): bool {
        return _.len == 0;
    }

    /// Returns true if this key is a binary (`-bin`) metadata key.
    pub fn isBinary(): bool {
        return _.is_binary;
    }

    /// Compares this `MetadataKey` against another `MetadataKey`.
    pub fn eqKey(other: MetadataKey): bool {
        if (_.len != other.len || _.is_binary != other.is_binary) {
            return false;
        }
        return bytesEqual(_.buf[0.._.len], other.buf[0..other.len]);
    }

    /// Performs a case-insensitive comparison of this key against a string.
    pub fn eqStr(other: string): bool {
        return bytesEqualIgnoreAsciiCase(_.buf[0.._.len], other);
    }

    /// Computes a 64-bit FNV-1a hash of the normalized key name.
    pub fn hashFnv1a(): u64 {
        let h: u64 = 14695981039346656037;
        let i: usize = 0;
        while (i < _.len) {
            h = (h ^ (_.buf[i] as u64)) *% 1099511628211;
            i += 1;
        }
        return h;
    }
}

/// An ASCII metadata key (cannot end with `-bin`).
pub type AsciiMetadataKey = MetadataKey;

/// A binary metadata key (must end with `-bin`).
pub type BinaryMetadataKey = MetadataKey;

/// Computes a 64-bit FNV-1a hash of a byte slice (ASCII lowercased).
pub fn hashKeyBytesIgnoreCase(src: []const u8): u64 {
    let h: u64 = 14695981039346656037;
    let i: usize = 0;
    while (i < src.len) {
        let b = src[i];
        if (b >= 65 && b <= 90) {
            b = b + 32;
        }
        h = (h ^ (b as u64)) *% 1099511628211;
        i += 1;
    }
    return h;
}

/// Allocates and copies a byte slice using `allocator`.
@cfg(FEATURE_TRANSPORT)
pub fn cloneBytesAlloc(allocator: Allocator, src: []const u8): ([]u8)? {
    let buf = unsafe { allocator.alloc(u8, src.len) } ?? return null;
    let i: usize = 0;
    while (i < src.len) {
        buf[i] = src[i];
        i += 1;
    }
    return buf;
}
