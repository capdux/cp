// Source: crates.io/tonic (https://github.com/hyperium/tonic)
// gRPC MetadataValue (ASCII and Base64-encoded Binary) with integer conversions,
// sensitivity flags, comparison helpers, and `FromIntegers` macro migration.

import {
    Ascii,
    Binary,
    InvalidMetadataValue,
    InvalidMetadataValueBytes,
    MetadataKey,
    ToStrError,
    base64DecodeInto,
    base64EncodeNoPadInto,
    base64EncodedLenNoPad,
    bytesEqual,
    isValidAsciiHeaderValue,
    isValidBase64Slice,
} from "./metadata_encoding.cp";

const FEATURE_TRANSPORT: bool = true;
const FEATURE_SERVER: bool = true;
const FEATURE_CHANNEL: bool = true;
const FEATURE_CODEGEN: bool = true;

/// Inline storage capacity for a single `MetadataValue` (1024 bytes).
pub const INLINE_VALUE_CAPACITY: usize = 1024;

/// AST macro migrated from Rust `tonic::metadata::value::from_integers!`.
/// Generates typed decimal-string `from_<int>` constructors on target value structs.
macro FromIntegers(target) {
    pub fn fromU16Macro(num: u16): target {
        return target.fromU64(num as u64);
    }
    pub fn fromI16Macro(num: i16): target {
        return target.fromI64(num as i64);
    }
    pub fn fromU32Macro(num: u32): target {
        return target.fromU64(num as u64);
    }
    pub fn fromI32Macro(num: i32): target {
        return target.fromI64(num as i64);
    }
    pub fn fromU64Macro(num: u64): target {
        return target.fromU64(num);
    }
    pub fn fromI64Macro(num: i64): target {
        return target.fromI64(num);
    }
}

/// Formats an unsigned 64-bit integer as base-10 ASCII into `out`.
/// Returns number of bytes written.
pub fn formatU64Ascii(num: u64, out: []u8): usize {
    if (out.len == 0) {
        return 0;
    }
    if (num == 0) {
        out[0] = 48;
        return 1;
    }
    let tmp: [24]u8 = [0; 24];
    let n = num;
    let count: usize = 0;
    while (n > 0 && count < 24) {
        tmp[count] = (48 + (n % 10)) as u8;
        n = n / 10;
        count += 1;
    }
    if (count > out.len) {
        return 0;
    }
    let i: usize = 0;
    while (i < count) {
        out[i] = tmp[count - 1 - i];
        i += 1;
    }
    return count;
}

/// Formats a signed 64-bit integer as base-10 ASCII into `out`.
/// Returns number of bytes written.
pub fn formatI64Ascii(num: i64, out: []u8): usize {
    if (out.len == 0) {
        return 0;
    }
    if (num >= 0) {
        return formatU64Ascii(num as u64, out);
    }
    out[0] = 45; // '-'
    let mag: u64 = 0;
    if (num == -9223372036854775807 - 1) {
        mag = 9223372036854775808;
    } else {
        mag = (0 - num) as u64;
    }
    const w = formatU64Ascii(mag, out[1..out.len]);
    if (w == 0) {
        return 0;
    }
    return w + 1;
}

/// Parses an ASCII base-10 unsigned 64-bit integer from `src`.
pub fn parseU64Ascii(src: []const u8): u64? {
    if (src.len == 0 || src.len > 20) {
        return null;
    }
    let acc: u64 = 0;
    let i: usize = 0;
    while (i < src.len) {
        const b = src[i];
        if (b < 48 || b > 57) {
            return null;
        }
        const digit: u64 = (b - 48) as u64;
        if (acc > 1844674407370955161) {
            return null;
        }
        acc = acc * 10 + digit;
        i += 1;
    }
    return acc;
}

/// Represents a custom metadata field value.
///
/// `MetadataValue` is used as the [`MetadataMap`] value. For ASCII metadata, the
/// inline buffer holds visible ASCII bytes (`0x20..=0x7E` or `0x09`). For Binary
/// metadata (`-bin` keys), the inline buffer holds standard Base64 wire bytes.
@[Copy, Clone, Debug, PartialEq, Eq, Hash]
pub struct MetadataValue {
    /// Wire-encoded bytes (ASCII for ASCII values, Base64 for Binary values).
    pub buf: [1024]u8,
    /// Number of valid wire-encoded bytes in `buf`.
    pub len: usize,
    /// True if this value holds Base64-encoded binary metadata (`-bin`).
    pub is_binary: bool,
    /// True if HPACK encoders should never index this sensitive metadata value.
    pub sensitive: bool,

    /// Creates an empty ASCII `MetadataValue`.
    pub static fn emptyAscii(): MetadataValue {
        const empty: [1024]u8 = [0; 1024];
        return MetadataValue {
            buf: empty,
            len: 0,
            is_binary: false,
            sensitive: false,
        };
    }

    /// Creates an empty Binary `MetadataValue`.
    pub static fn emptyBinary(): MetadataValue {
        const empty: [1024]u8 = [0; 1024];
        return MetadataValue {
            buf: empty,
            len: 0,
            is_binary: true,
            sensitive: false,
        };
    }

    /// Converts a static string to an ASCII `MetadataValue`.
    /// Validates that only visible ASCII (32..=126) or HTAB (9) are present.
    pub static fn fromStaticAscii(src: string): MetadataValue? {
        if (src.len > INLINE_VALUE_CAPACITY || !isValidAsciiHeaderValue(src)) {
            return null;
        }
        let buf: [1024]u8 = [0; 1024];
        let i: usize = 0;
        while (i < src.len) {
            buf[i] = src[i];
            i += 1;
        }
        return MetadataValue {
            buf: buf,
            len: src.len,
            is_binary: false,
            sensitive: false,
        };
    }

    /// Converts a static Base64 string to a Binary `MetadataValue`.
    /// Validates that `src` is valid Base64.
    pub static fn fromStaticBinary(src: string): MetadataValue? {
        if (src.len > INLINE_VALUE_CAPACITY || !isValidBase64Slice(src)) {
            return null;
        }
        let buf: [1024]u8 = [0; 1024];
        let i: usize = 0;
        while (i < src.len) {
            buf[i] = src[i];
            i += 1;
        }
        return MetadataValue {
            buf: buf,
            len: src.len,
            is_binary: true,
            sensitive: false,
        };
    }

    /// Converts raw bytes into an ASCII `MetadataValue`.
    pub static fn fromAsciiBytes(src: []const u8): MetadataValue? {
        if (src.len > INLINE_VALUE_CAPACITY || !isValidAsciiHeaderValue(src)) {
            return null;
        }
        let buf: [1024]u8 = [0; 1024];
        let i: usize = 0;
        while (i < src.len) {
            buf[i] = src[i];
            i += 1;
        }
        return MetadataValue {
            buf: buf,
            len: src.len,
            is_binary: false,
            sensitive: false,
        };
    }

    /// Encodes raw binary bytes into a Base64 (no-pad) Binary `MetadataValue`.
    /// Mirrors `BinaryMetadataValue::from_bytes`.
    pub static fn fromBytes(src: []const u8): MetadataValue? {
        const encoded_len = base64EncodedLenNoPad(src.len);
        if (encoded_len > INLINE_VALUE_CAPACITY) {
            return null;
        }
        let buf: [1024]u8 = [0; 1024];
        const written = base64EncodeNoPadInto(src, buf[0..1024]);
        if (src.len > 0 && written == 0) {
            return null;
        }
        return MetadataValue {
            buf: buf,
            len: written,
            is_binary: true,
            sensitive: false,
        };
    }

    /// Converts a string slice into an ASCII `MetadataValue` (mirrors `FromStr` / `try_from`).
    pub static fn tryFromStr(src: string): MetadataValue? {
        return MetadataValue.fromStaticAscii(src);
    }

    /// Converts raw bytes into an ASCII `MetadataValue` without validation.
    pub static fn fromRawUnchecked(src: []const u8, is_binary: bool): MetadataValue {
        let buf: [1024]u8 = [0; 1024];
        let lim = src.len;
        if (lim > INLINE_VALUE_CAPACITY) {
            lim = INLINE_VALUE_CAPACITY;
        }
        let i: usize = 0;
        while (i < lim) {
            buf[i] = src[i];
            i += 1;
        }
        return MetadataValue {
            buf: buf,
            len: lim,
            is_binary: is_binary,
            sensitive: false,
        };
    }

    /// Converts a `MetadataKey` into an ASCII `MetadataValue`.
    pub static fn fromKey(key: MetadataKey): MetadataValue {
        let buf: [1024]u8 = [0; 1024];
        const kbytes = key.asBytes();
        let i: usize = 0;
        while (i < kbytes.len && i < INLINE_VALUE_CAPACITY) {
            buf[i] = kbytes[i];
            i += 1;
        }
        return MetadataValue {
            buf: buf,
            len: kbytes.len,
            is_binary: false,
            sensitive: false,
        };
    }

    /// Converts a `u16` integer into an ASCII `MetadataValue`.
    pub static fn fromU16(num: u16): MetadataValue {
        return MetadataValue.fromU64(num as u64);
    }

    /// Converts an `i16` integer into an ASCII `MetadataValue`.
    pub static fn fromI16(num: i16): MetadataValue {
        return MetadataValue.fromI64(num as i64);
    }

    /// Converts a `u32` integer into an ASCII `MetadataValue`.
    pub static fn fromU32(num: u32): MetadataValue {
        return MetadataValue.fromU64(num as u64);
    }

    /// Converts an `i32` integer into an ASCII `MetadataValue`.
    pub static fn fromI32(num: i32): MetadataValue {
        return MetadataValue.fromI64(num as i64);
    }

    /// Converts a `u64` integer into an ASCII `MetadataValue`.
    pub static fn fromU64(num: u64): MetadataValue {
        let buf: [1024]u8 = [0; 1024];
        const n = formatU64Ascii(num, buf[0..1024]);
        return MetadataValue {
            buf: buf,
            len: n,
            is_binary: false,
            sensitive: false,
        };
    }

    /// Converts an `i64` integer into an ASCII `MetadataValue`.
    pub static fn fromI64(num: i64): MetadataValue {
        let buf: [1024]u8 = [0; 1024];
        const n = formatI64Ascii(num, buf[0..1024]);
        return MetadataValue {
            buf: buf,
            len: n,
            is_binary: false,
            sensitive: false,
        };
    }

    /// Converts a `usize` integer into an ASCII `MetadataValue`.
    pub static fn fromUsize(num: usize): MetadataValue {
        return MetadataValue.fromU64(num as u64);
    }

    /// Converts an `isize` integer into an ASCII `MetadataValue`.
    pub static fn fromIsize(num: isize): MetadataValue {
        return MetadataValue.fromI64(num as i64);
    }

    /// Returns true if the `MetadataValue` has a length of zero bytes
    /// (for Binary values, true if the Base64 decodes to zero bytes).
    pub fn isEmpty(): bool {
        if (_.is_binary) {
            return Binary.isEmpty(_.buf[0.._.len]);
        }
        return _.len == 0;
    }

    /// Returns the wire-encoded byte length of this metadata value.
    pub fn length(): usize {
        return _.len;
    }

    /// Returns true if this value represents binary (`-bin`) metadata.
    pub fn isBinary(): bool {
        return _.is_binary;
    }

    /// Marks that this metadata value represents sensitive information (HPACK never-index).
    pub fn setSensitive(*_, val: bool) {
        _.sensitive = val;
    }

    /// Returns true if the value represents sensitive data.
    pub fn isSensitive(): bool {
        return _.sensitive;
    }

    /// Returns the wire-encoded byte slice (raw ASCII or Base64 for binary).
    pub fn asEncodedBytes(): []const u8 {
        return _.buf[0.._.len];
    }

    /// Returns the byte slice for ASCII metadata values.
    /// For binary metadata values, returns the Base64-encoded wire bytes.
    pub fn asBytes(): []const u8 {
        return _.buf[0.._.len];
    }

    /// Converts an ASCII `MetadataValue` to a string slice.
    /// Returns `null` if this value is binary or contains non-ASCII bytes.
    pub fn toStr(): string? {
        if (_.is_binary) {
            return null;
        }
        if (!isValidAsciiHeaderValue(_.buf[0.._.len])) {
            return null;
        }
        return _.buf[0.._.len];
    }

    /// Decodes this `MetadataValue` into `out` (copies ASCII bytes directly, or
    /// Base64-decodes binary values). Returns bytes written, or `-1` on error.
    pub fn toBytesInto(out: []u8): i64 {
        if (!_.is_binary) {
            if (_.len > out.len) {
                return -1;
            }
            let i: usize = 0;
            while (i < _.len) {
                out[i] = _.buf[i];
                i += 1;
            }
            return _.len as i64;
        }
        return base64DecodeInto(_.buf[0.._.len], out);
    }

    /// Compares this `MetadataValue` with another `MetadataValue` semantically
    /// (sensitivity is NOT factored into equality, matching tonic).
    pub fn eqValue(other: MetadataValue): bool {
        if (_.is_binary != other.is_binary) {
            return false;
        }
        if (_.is_binary) {
            return Binary.valuesEqual(_.buf[0.._.len], other.buf[0..other.len]);
        }
        return bytesEqual(_.buf[0.._.len], other.buf[0..other.len]);
    }

    /// Compares this `MetadataValue` against a raw byte slice (decodes Base64 for Binary values).
    pub fn eqBytes(other: []const u8): bool {
        if (!_.is_binary) {
            return bytesEqual(_.buf[0.._.len], other);
        }
        let decoded: [1024]u8 = [0; 1024];
        const n = base64DecodeInto(_.buf[0.._.len], decoded[0..1024]);
        if (n < 0) {
            return bytesEqual(_.buf[0.._.len], other);
        }
        return bytesEqual(decoded[0..(n as usize)], other);
    }

    /// Compares this `MetadataValue` against a string slice.
    pub fn eqStr(other: string): bool {
        return _.eqBytes(other);
    }

    /// Lexicographically compares two `MetadataValue` instances (`-1`, `0`, `1`).
    pub fn cmpValue(other: MetadataValue): i32 {
        const a = _.buf[0.._.len];
        const b = other.buf[0..other.len];
        let min_len = a.len;
        if (b.len < min_len) {
            min_len = b.len;
        }
        let i: usize = 0;
        while (i < min_len) {
            if (a[i] < b[i]) {
                return -1;
            }
            if (a[i] > b[i]) {
                return 1;
            }
            i += 1;
        }
        if (a.len < b.len) {
            return -1;
        }
        if (a.len > b.len) {
            return 1;
        }
        return 0;
    }

    /// Computes a 64-bit FNV-1a hash of the value's wire bytes.
    pub fn hashFnv1a(): u64 {
        let h: u64 = 14695981039346656037;
        let i: usize = 0;
        while (i < _.len) {
            h = (h ^ (_.buf[i] as u64)) *% 1099511628211;
            i += 1;
        }
        return h;
    }

    /// Parses this ASCII metadata value as an unsigned 64-bit integer.
    pub fn parseU64(): u64? {
        if (_.is_binary) {
            return null;
        }
        return parseU64Ascii(_.buf[0.._.len]);
    }
}

/// An ASCII metadata value.
pub type AsciiMetadataValue = MetadataValue;

/// A binary metadata value (Base64-encoded on the wire).
pub type BinaryMetadataValue = MetadataValue;
