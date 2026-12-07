// Port of `serde_cbor/src/tags.rs` — CBOR semantic tags (Major Type 6),
// `Tagged(T)` wrapper, standard RFC 7049 / RFC 8949 tag constants, and
// thread-local `currentCborTag()` tracking.

const std = @import("std");

// ============================================================================
// Standard IANA / RFC 7049 / RFC 8949 CBOR Semantic Tag Numbers
// ============================================================================

/// Standard date/time string (RFC 3339).
export const TAG_DATETIME_STR: u64 = 0;
/// Epoch-based date/time (integer or float seconds since 1970-01-01T00:00Z).
export const TAG_EPOCH_TIME: u64 = 1;
/// Positive bignum (byte string).
export const TAG_POSITIVE_BIGNUM: u64 = 2;
/// Negative bignum (byte string, value is `-1 - n`).
export const TAG_NEGATIVE_BIGNUM: u64 = 3;
/// Decimal fraction `[exponent, mantissa]`.
export const TAG_DECIMAL_FRACTION: u64 = 4;
/// Bigfloat `[exponent, mantissa]`.
export const TAG_BIGFLOAT: u64 = 5;
/// Expected conversion to base64url encoding.
export const TAG_EXPECTED_BASE64URL: u64 = 21;
/// Expected conversion to base64 encoding.
export const TAG_EXPECTED_BASE64: u64 = 22;
/// Expected conversion to base16 encoding.
export const TAG_EXPECTED_BASE16: u64 = 23;
/// Encoded CBOR data item (byte string).
export const TAG_ENCODED_CBOR: u64 = 24;
/// URI (UTF-8 text string).
export const TAG_URI: u64 = 32;
/// Base64url-encoded text string.
export const TAG_BASE64URL: u64 = 33;
/// Base64-encoded text string.
export const TAG_BASE64: u64 = 34;
/// Regular expression (PCRE / ECMA-262).
export const TAG_REGEX: u64 = 35;
/// MIME message (RFC 2045).
export const TAG_MIME_MESSAGE: u64 = 36;
/// Self-described CBOR magic tag (`0xd9 0xd9 0xf7`).
export const TAG_SELF_DESCRIBE: u64 = 55799;

/// Special internal sentinel name used by serde_cbor for tagged values.
export const CBOR_TAG_NEWTYPE_NAME: []const u8 = "@@TAGGED@@";

/// Thread-local storage holding the most recently encountered CBOR tag during
/// deserialization (mirrors `serde_cbor::tags::current_cbor_tag`).
threadlocal let tls_current_tag: u64? = null;

/// Returns the CBOR tag currently active during deserialization, or `null`.
export fn currentCborTag() -> u64? {
    return tls_current_tag;
}

/// Sets the thread-local active CBOR tag and returns the previous value.
export fn setCurrentCborTag(tag: u64?) -> u64? {
    const prev = tls_current_tag;
    tls_current_tag = tag;
    return prev;
}

/// Clears the thread-local active CBOR tag.
export fn clearCurrentCborTag() {
    tls_current_tag = null;
}

/// Generic wrapper pairing any value `T` with an optional CBOR semantic tag.
/// Mirrors `serde_cbor::tags::Tagged<T>`.
export fn Tagged(comptime T: type) -> type {
    return struct {
        pub const IS_CBOR_TAGGED = true;
        pub const ValueType = T;

        /// Optional CBOR semantic tag number (Major Type 6).
        tag: u64?,
        /// Underlying payload value.
        value: T,

        /// Wraps `value` with an explicit semantic `tag`.
        pub static fn init(tag: u64?, value: T) -> @This() {
            return @This() { tag: tag, value: value };
        }

        /// Wraps `value` with a specific concrete `tag_num`.
        pub static fn withTag(tag_num: u64, value: T) -> @This() {
            return @This() { tag: tag_num, value: value };
        }

        /// Wraps `value` without a tag (`tag = null`).
        pub static fn untagged(value: T) -> @This() {
            return @This() { tag: null, value: value };
        }

        /// Returns `true` if a CBOR tag is present.
        pub fn hasTag() -> bool {
            return _.tag != null;
        }

        /// Returns `true` if the tag matches `expected`.
        pub fn hasTagValue(expected: u64) -> bool {
            if (t := _.tag) {
                return t == expected;
            }
            return false;
        }

        /// Unwraps and returns the inner value.
        pub fn intoInner() -> T {
            return _.value;
        }
    };
}

/// Returns a human-readable name for well-known RFC 7049 / RFC 8949 CBOR tags.
export fn tagDescription(tag: u64) -> []const u8 {
    return switch (tag) {
        TAG_DATETIME_STR => "standard date/time string",
        TAG_EPOCH_TIME => "epoch-based date/time",
        TAG_POSITIVE_BIGNUM => "positive bignum",
        TAG_NEGATIVE_BIGNUM => "negative bignum",
        TAG_DECIMAL_FRACTION => "decimal fraction",
        TAG_BIGFLOAT => "bigfloat",
        TAG_EXPECTED_BASE64URL => "expected base64url encoding",
        TAG_EXPECTED_BASE64 => "expected base64 encoding",
        TAG_EXPECTED_BASE16 => "expected base16 encoding",
        TAG_ENCODED_CBOR => "encoded CBOR data item",
        TAG_URI => "URI",
        TAG_BASE64URL => "base64url",
        TAG_BASE64 => "base64",
        TAG_REGEX => "regular expression",
        TAG_MIME_MESSAGE => "MIME message",
        TAG_SELF_DESCRIBE => "self-described CBOR",
        else => "custom CBOR tag",
    };
}
