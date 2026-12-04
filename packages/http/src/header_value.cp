// Source: crates.io/http (https://github.com/hyperium/http)
// @cap/http::header_value — HTTP header field values (`HeaderValue`, `InvalidHeaderValue`, `ToStrError`, `from_integers!` macro)
// 1:1 parity port of crates.io `http` v1.5.0 `src/header/value.rs`.

import { HeaderName } from "./header_name.cp";

const FEATURE_STD: bool = true;

/// Maximum inline byte capacity for a `HeaderValue` in zero-heap CP storage.
pub const HEADER_VALUE_MAX_LEN: usize = 512;

/// A possible error when converting a `HeaderValue` from a string or byte slice.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct InvalidHeaderValue {
    _priv: u8,

    /// Construct a new `InvalidHeaderValue` error.
    pub static fn new(): InvalidHeaderValue {
        return InvalidHeaderValue { _priv: 0 as u8 };
    }

    /// Return the human-readable error message (mirroring `fmt::Display`).
    pub fn message(): string {
        return "failed to parse header value";
    }

    /// Return the debug representation (mirroring `fmt::Debug`).
    pub fn debugName(): string {
        return "InvalidHeaderValue";
    }
}

/// A possible error when converting a `HeaderValue` to a string representation.
///
/// Header field values may contain opaque bytes, in which case it is not
/// possible to represent the value as a visible ASCII string.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ToStrError {
    _priv: u8,

    /// Construct a new `ToStrError`.
    pub static fn new(): ToStrError {
        return ToStrError { _priv: 0 as u8 };
    }

    /// Return the human-readable error message (mirroring `fmt::Display`).
    pub fn message(): string {
        return "failed to convert header to a str";
    }

    /// Return the debug representation (mirroring `fmt::Debug`).
    pub fn debugName(): string {
        return "ToStrError";
    }
}

/// Result of parsing or constructing a `HeaderValue`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub enum HeaderValueResult {
    /// Successfully constructed `HeaderValue`.
    Ok(HeaderValue),
    /// Invalid header value error.
    Err(InvalidHeaderValue),
}

/// Result of converting a `HeaderValue` to a visible ASCII string slice.
@[Copy, Clone, PartialEq, Eq, Debug]
pub enum HeaderValueStrResult {
    /// Valid visible ASCII string slice.
    Ok(string),
    /// Opaque non-visible bytes error.
    Err(ToStrError),
}

/// Return `true` if `b` is a visible ASCII byte (`32..=126`) or horizontal tab (`9`).
/// Matches `is_visible_ascii` in `http-1.5.0/src/header/value.rs`.
pub fn isVisibleAscii(b: u8): bool {
    return (b >= (32 as u8) && b < (127 as u8)) || b == (9 as u8);
}

/// Return `true` if `b` is a valid HTTP header value octet (`32..=255` excluding `127`, or `9`).
/// Matches `is_valid` in `http-1.5.0/src/header/value.rs`.
pub fn isValidHeaderValueByte(b: u8): bool {
    return (b >= (32 as u8) && b != (127 as u8)) || b == (9 as u8);
}

/// Represents an HTTP header field value.
///
/// In practice, HTTP header field values are usually valid ASCII. However, the
/// HTTP spec allows for a header value to contain opaque octets (`128..=255`).
/// Use `toStr()` to check for visible ASCII, or `asBytes()` for raw octets.
/// Values can also be marked sensitive via `setSensitive(true)` so `debugFmt`
/// masks them as `"Sensitive"`.
@[Copy, Clone, Debug]
pub struct HeaderValue {
    /// Raw header value octets.
    pub data: [512]u8,
    /// Number of valid bytes stored in `data`.
    pub len_bytes: u16,
    /// Whether this value represents sensitive information (masked in debug output).
    pub is_sensitive: bool,

    /// Construct an empty `HeaderValue` (`""`).
    pub static fn empty(): HeaderValue {
        return HeaderValue {
            data: [0 as u8; 512],
            len_bytes: 0 as u16,
            is_sensitive: false,
        };
    }

    /// Convert a static string to a `HeaderValue` (mirrors `HeaderValue::from_static`).
    pub static fn fromStatic(src: string): HeaderValue {
        let out = HeaderValue.empty();
        const n = if (src.len < HEADER_VALUE_MAX_LEN) src.len else HEADER_VALUE_MAX_LEN;
        let i: usize = 0;
        while (i < n) : (i += 1) {
            out.data[i] = src[i];
        }
        out.len_bytes = n as u16;
        return out;
    }

    /// Attempt to convert a string to a `HeaderValue`.
    /// Rejects control characters and DEL (`127`).
    pub static fn fromStr(src: string): HeaderValueResult {
        return HeaderValue.fromBytes(src);
    }

    /// Converts a `HeaderName` into a `HeaderValue` infallibly.
    pub static fn fromName(name: HeaderName): HeaderValue {
        return HeaderValue.fromStatic(name.asStr());
    }

    /// Attempt to convert a byte slice to a `HeaderValue`.
    /// Permits byte values `32..=255` excluding `127`, plus horizontal tab (`9`).
    pub static fn fromBytes(src: []const u8): HeaderValueResult {
        if (src.len > HEADER_VALUE_MAX_LEN) {
            return HeaderValueResult.Err(InvalidHeaderValue.new());
        }
        let bad: bool = false;
        let i: usize = 0;
        while (i < src.len) : (i += 1) {
            if (!isValidHeaderValueByte(src[i])) {
                bad = true;
            }
        }
        if (bad) {
            return HeaderValueResult.Err(InvalidHeaderValue.new());
        }
        let out = HeaderValue.empty();
        i = 0;
        while (i < src.len) : (i += 1) {
            out.data[i] = src[i];
        }
        out.len_bytes = src.len as u16;
        return HeaderValueResult.Ok(out);
    }

    /// Attempt to convert a shared byte buffer to a `HeaderValue`
    /// (mirrors `HeaderValue::from_maybe_shared`).
    pub static fn fromMaybeShared(src: []const u8): HeaderValueResult {
        return HeaderValue.fromBytes(src);
    }

    /// Convert a byte slice directly into a `HeaderValue` without validation
    /// (mirrors `HeaderValue::from_maybe_shared_unchecked`).
    pub static fn fromMaybeSharedUnchecked(src: []const u8): HeaderValue {
        let out = HeaderValue.empty();
        const n = if (src.len < HEADER_VALUE_MAX_LEN) src.len else HEADER_VALUE_MAX_LEN;
        let i: usize = 0;
        while (i < n) : (i += 1) {
            out.data[i] = src[i];
        }
        out.len_bytes = n as u16;
        return out;
    }

    /// Migrated from Rust `macro_rules! from_integers!` (`http-1.5.0/src/header/value.rs`).
    /// Converts a `u16` to its decimal ASCII `HeaderValue`.
    pub static fn fromU16(num: u16): HeaderValue {
        return formatUnsignedHeaderValue(num as u64);
    }

    /// Migrated from Rust `macro_rules! from_integers!` (`http-1.5.0/src/header/value.rs`).
    /// Converts an `i16` to its decimal ASCII `HeaderValue`.
    pub static fn fromI16(num: i16): HeaderValue {
        return formatSignedHeaderValue(num as i64);
    }

    /// Migrated from Rust `macro_rules! from_integers!` (`http-1.5.0/src/header/value.rs`).
    /// Converts a `u32` to its decimal ASCII `HeaderValue`.
    pub static fn fromU32(num: u32): HeaderValue {
        return formatUnsignedHeaderValue(num as u64);
    }

    /// Migrated from Rust `macro_rules! from_integers!` (`http-1.5.0/src/header/value.rs`).
    /// Converts an `i32` to its decimal ASCII `HeaderValue`.
    pub static fn fromI32(num: i32): HeaderValue {
        return formatSignedHeaderValue(num as i64);
    }

    /// Migrated from Rust `macro_rules! from_integers!` (`http-1.5.0/src/header/value.rs`).
    /// Converts a `u64` to its decimal ASCII `HeaderValue`.
    pub static fn fromU64(num: u64): HeaderValue {
        return formatUnsignedHeaderValue(num);
    }

    /// Migrated from Rust `macro_rules! from_integers!` (`http-1.5.0/src/header/value.rs`).
    /// Converts an `i64` to its decimal ASCII `HeaderValue`.
    pub static fn fromI64(num: i64): HeaderValue {
        return formatSignedHeaderValue(num);
    }

    /// Migrated from Rust `macro_rules! from_integers!` (`http-1.5.0/src/header/value.rs`).
    /// Converts a `usize` to its decimal ASCII `HeaderValue`.
    pub static fn fromUsize(num: usize): HeaderValue {
        return formatUnsignedHeaderValue(num as u64);
    }

    /// Migrated from Rust `macro_rules! from_integers!` (`http-1.5.0/src/header/value.rs`).
    /// Converts an `isize` to its decimal ASCII `HeaderValue`.
    pub static fn fromIsize(num: isize): HeaderValue {
        return formatSignedHeaderValue(num as i64);
    }

    /// Yields a `string` slice if the `HeaderValue` only contains visible ASCII chars.
    pub fn toStr(): HeaderValueStrResult {
        const bytes = _.asBytes();
        let bad: bool = false;
        let i: usize = 0;
        while (i < bytes.len) : (i += 1) {
            if (!isVisibleAscii(bytes[i])) {
                bad = true;
            }
        }
        if (bad) {
            return HeaderValueStrResult.Err(ToStrError.new());
        }
        return HeaderValueStrResult.Ok(_.data[0..(_.len_bytes as usize)]);
    }

    /// Returns the length of `self` in bytes.
    pub fn len(): usize {
        return _.len_bytes as usize;
    }

    /// Returns `true` if the `HeaderValue` has a length of zero bytes.
    pub fn isEmpty(): bool {
        return _.len_bytes == (0 as u16);
    }

    /// Converts a `HeaderValue` to a byte slice.
    pub fn asBytes(): []const u8 {
        return _.data[0..(_.len_bytes as usize)];
    }

    /// Mark that the header value represents sensitive information.
    pub fn setSensitive(*_, val: bool) {
        _.is_sensitive = val;
    }

    /// Returns `true` if the value represents sensitive data.
    ///
    /// Note that sensitivity is not factored into equality or ordering.
    pub fn isSensitive(): bool {
        return _.is_sensitive;
    }

    /// Compare equality with another `HeaderValue` (ignoring sensitivity).
    pub fn eq(other: HeaderValue): bool {
        return hvBytesEq(_.asBytes(), other.asBytes());
    }

    /// Compare equality directly against a byte slice.
    pub fn eqBytes(other: []const u8): bool {
        return hvBytesEq(_.asBytes(), other);
    }

    /// Compare equality directly against a string slice.
    pub fn eqStr(other: string): bool {
        return hvBytesEq(_.asBytes(), other);
    }

    /// Lexicographical comparison against another `HeaderValue` (`-1`, `0`, `1`).
    pub fn cmp(other: HeaderValue): i8 {
        const a = _.asBytes();
        const b = other.asBytes();
        const min_len = if (a.len < b.len) a.len else b.len;
        let i: usize = 0;
        while (i < min_len) : (i += 1) {
            if (a[i] < b[i]) { return -1 as i8; }
            if (a[i] > b[i]) { return 1 as i8; }
        }
        if (a.len < b.len) { return -1 as i8; }
        if (a.len > b.len) { return 1 as i8; }
        return 0 as i8;
    }

    /// Compute a 64-bit FNV-1a hash of the header value bytes (ignoring sensitivity).
    pub fn hashValue(): u64 {
        const bytes = _.asBytes();
        let h: u64 = 14695981039346656037 as u64;
        let i: usize = 0;
        while (i < bytes.len) : (i += 1) {
            h = (h ^ (bytes[i] as u64)) *% (1099511628211 as u64);
        }
        return h;
    }

    /// Format this `HeaderValue` for debugging into `out` (mirrors `fmt::Debug for HeaderValue`).
    /// Sensitive values format as `"Sensitive"`; non-visible bytes are escaped as `\xNN`.
    @cfg(FEATURE_STD)
    pub fn debugFmt(out: []u8): usize {
        if (_.is_sensitive) {
            return hvCopyStr(out, 0, "Sensitive");
        }
        let pos: usize = 0;
        if (pos < out.len) { out[pos] = 34 as u8; pos += 1; } // '"'
        const bytes = _.asBytes();
        let i: usize = 0;
        while (i < bytes.len) : (i += 1) {
            const b = bytes[i];
            if (b == (34 as u8)) {
                pos = hvCopyStr(out, pos, "\\\"");
            } else if (!isVisibleAscii(b)) {
                pos = hvCopyStr(out, pos, "\\x");
                const hex = "0123456789abcdef";
                if (pos < out.len) { out[pos] = hex[(b >> 4) as usize]; pos += 1; }
                if (pos < out.len) { out[pos] = hex[(b & (0x0F as u8)) as usize]; pos += 1; }
            } else {
                if (pos < out.len) { out[pos] = b; pos += 1; }
            }
        }
        if (pos < out.len) { out[pos] = 34 as u8; pos += 1; } // '"'
        return pos;
    }

    /// Construct a `HeaderValue` from a boolean (`"true"` or `"false"`).
    pub static fn fromBool(val: bool): HeaderValue {
        if (val) {
            return HeaderValue.fromStatic("true");
        }
        return HeaderValue.fromStatic("false");
    }

    /// Validate that `src` contains only visible ASCII characters and construct a `HeaderValue`.
    pub static fn fromVisibleStr(src: string): HeaderValueResult {
        if (src.len > HEADER_VALUE_MAX_LEN) {
            return HeaderValueResult.Err(InvalidHeaderValue.new());
        }
        let i: usize = 0;
        while (i < src.len) : (i += 1) {
            if (!isVisibleAscii(src[i])) {
                return HeaderValueResult.Err(InvalidHeaderValue.new());
            }
        }
        return HeaderValueResult.Ok(HeaderValue.fromStatic(src));
    }

    /// Parse this `HeaderValue` as an unsigned 64-bit decimal integer (e.g. `Content-Length`),
    /// returning `null` if empty or containing non-digit bytes.
    pub fn parseU64(): u64? {
        const bytes = _.asBytes();
        if (bytes.len == 0 || bytes.len > 20) {
            return null;
        }
        let acc: u64 = 0 as u64;
        let i: usize = 0;
        while (i < bytes.len) : (i += 1) {
            const b = bytes[i];
            if (b < (48 as u8) || b > (57 as u8)) {
                return null;
            }
            const digit = (b - (48 as u8)) as u64;
            if (acc > ((18446744073709551615 as u64) - digit) / (10 as u64)) {
                return null;
            }
            acc = acc * (10 as u64) + digit;
        }
        return acc;
    }

    /// Parse this `HeaderValue` as a signed 64-bit decimal integer, or `null` if invalid.
    pub fn parseI64(): i64? {
        const bytes = _.asBytes();
        if (bytes.len == 0) {
            return null;
        }
        let start: usize = 0;
        let neg: bool = false;
        if (bytes[0] == (45 as u8)) {
            neg = true;
            start = 1;
        } else if (bytes[0] == (43 as u8)) {
            start = 1;
        }
        if (start >= bytes.len) {
            return null;
        }
        let acc: u64 = 0 as u64;
        let i = start;
        while (i < bytes.len) : (i += 1) {
            const b = bytes[i];
            if (b < (48 as u8) || b > (57 as u8)) {
                return null;
            }
            acc = acc * (10 as u64) + ((b - (48 as u8)) as u64);
        }
        if (neg) {
            return (0 as i64) - (acc as i64);
        }
        return acc as i64;
    }

    /// Return `true` if this `HeaderValue` starts with `prefix`.
    pub fn startsWith(prefix: []const u8): bool {
        const bytes = _.asBytes();
        if (prefix.len > bytes.len) {
            return false;
        }
        return hvBytesEq(bytes[0..prefix.len], prefix);
    }

    /// Return `true` if this `HeaderValue` ends with `suffix`.
    pub fn endsWith(suffix: []const u8): bool {
        const bytes = _.asBytes();
        if (suffix.len > bytes.len) {
            return false;
        }
        return hvBytesEq(bytes[(bytes.len - suffix.len)..bytes.len], suffix);
    }

    /// Return `true` if this `HeaderValue` equals `other` ASCII case-insensitively.
    pub fn eqIgnoreAsciiCase(other: string): bool {
        const bytes = _.asBytes();
        if (bytes.len != other.len) {
            return false;
        }
        let i: usize = 0;
        while (i < bytes.len) : (i += 1) {
            let ca = bytes[i];
            let cb = other[i];
            if (ca >= (65 as u8) && ca <= (90 as u8)) { ca = ca + (32 as u8); }
            if (cb >= (65 as u8) && cb <= (90 as u8)) { cb = cb + (32 as u8); }
            if (ca != cb) {
                return false;
            }
        }
        return true;
    }

    /// Return a copy of this `HeaderValue` with leading and trailing OWS (`' '` / `'\t'`) trimmed.
    pub fn trimmed(): HeaderValue {
        const bytes = _.asBytes();
        let start: usize = 0;
        while (start < bytes.len && (bytes[start] == (32 as u8) || bytes[start] == (9 as u8))) : (start += 1) {}
        let end = bytes.len;
        while (end > start && (bytes[end - 1] == (32 as u8) || bytes[end - 1] == (9 as u8))) : (end -= 1) {}
        let out = HeaderValue.fromMaybeSharedUnchecked(bytes[start..end]);
        out.is_sensitive = _.is_sensitive;
        return out;
    }

    /// Return a copy of this `HeaderValue` with ASCII uppercase letters converted to lowercase.
    pub fn toLowercase(): HeaderValue {
        let out = _;
        let i: usize = 0;
        while (i < (out.len_bytes as usize)) : (i += 1) {
            if (out.data[i] >= (65 as u8) && out.data[i] <= (90 as u8)) {
                out.data[i] = out.data[i] + (32 as u8);
            }
        }
        return out;
    }
}

/// Zero-allocation iterator over RFC 9110 comma-separated header field-value items
/// (e.g. `Cache-Control`, `Accept`, `Vary`), respecting quoted-strings (`"..."`).
@[Copy, Clone, Debug]
pub struct HeaderValueListIter {
    /// Source header value bytes.
    pub value: HeaderValue,
    /// Current scan offset.
    pub pos: usize,

    /// Construct a list iterator over `val`.
    pub static fn new(val: HeaderValue): HeaderValueListIter {
        return HeaderValueListIter {
            value: val,
            pos: 0,
        };
    }

    /// Return the next non-empty, OWS-trimmed item in the comma-separated list, or `null`.
    pub fn next(*_): HeaderValue? {
        const bytes = _.value.asBytes();
        const total = bytes.len;
        while (_.pos < total) {
            let start = _.pos;
            let in_quotes: bool = false;
            let escaped: bool = false;
            while (_.pos < total) : (_.pos += 1) {
                const b = bytes[_.pos];
                if (escaped) {
                    escaped = false;
                    continue;
                }
                if (b == (92 as u8) && in_quotes) { // '\\'
                    escaped = true;
                    continue;
                }
                if (b == (34 as u8)) { // '"'
                    in_quotes = !in_quotes;
                    continue;
                }
                if (b == (44 as u8) && !in_quotes) { // ','
                    break;
                }
            }
            const end = _.pos;
            if (_.pos < total && bytes[_.pos] == (44 as u8)) {
                _.pos += 1;
            }
            // Trim OWS
            let s = start;
            let e = end;
            while (s < e && (bytes[s] == (32 as u8) || bytes[s] == (9 as u8))) : (s += 1) {}
            while (e > s && (bytes[e - 1] == (32 as u8) || bytes[e - 1] == (9 as u8))) : (e -= 1) {}
            if (e > s) {
                return HeaderValue.fromMaybeSharedUnchecked(bytes[s..e]);
            }
        }
        return null;
    }
}

/// Format an unsigned 64-bit integer as decimal ASCII into a `HeaderValue`.
/// Backing helper for migrated `from_integers!` macro.
pub fn formatUnsignedHeaderValue(num: u64): HeaderValue {
    let out = HeaderValue.empty();
    if (num == (0 as u64)) {
        out.data[0] = 48 as u8; // '0'
        out.len_bytes = 1 as u16;
        return out;
    }
    let tmp: [24]u8 = [0 as u8; 24];
    let n: usize = 0;
    let v = num;
    while (v > (0 as u64)) {
        const digit = (v % (10 as u64)) as u8;
        tmp[n] = (48 as u8) + digit;
        n += 1;
        v = v / (10 as u64);
    }
    let i: usize = 0;
    while (i < n) : (i += 1) {
        out.data[i] = tmp[n - 1 - i];
    }
    out.len_bytes = n as u16;
    return out;
}

/// Format a signed 64-bit integer as decimal ASCII into a `HeaderValue`.
/// Backing helper for migrated `from_integers!` macro.
pub fn formatSignedHeaderValue(num: i64): HeaderValue {
    if (num >= (0 as i64)) {
        return formatUnsignedHeaderValue(num as u64);
    }
    let out = HeaderValue.empty();
    out.data[0] = 45 as u8; // '-'
    let mag: u64 = 0 as u64;
    if (num == (-9223372036854775807 as i64) - (1 as i64)) {
        mag = 9223372036854775808 as u64;
    } else {
        mag = (0 - num) as u64;
    }
    const digits = formatUnsignedHeaderValue(mag);
    let i: usize = 0;
    while (i < digits.len()) : (i += 1) {
        out.data[1 + i] = digits.data[i];
    }
    out.len_bytes = (1 + digits.len()) as u16;
    return out;
}

/// Exact byte slice equality helper.
fn hvBytesEq(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) {
        return false;
    }
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        if (a[i] != b[i]) {
            return false;
        }
    }
    return true;
}

/// Copy `src` into `out[pos..]` and return updated offset.
fn hvCopyStr(out: []u8, pos: usize, src: string): usize {
    let p = pos;
    let i: usize = 0;
    while (i < src.len && p < out.len) : (i += 1) {
        out[p] = src[i];
        p += 1;
    }
    return p;
}
