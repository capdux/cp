// Source: crates.io/uuid-simd@0.8.0 (https://github.com/Nugine/simd, MIT) | Upstream LOC: 785 -> CP LOC: 964 (122.8%)
//
// SIMD-accelerated UUID operations.
// Ported 1:1 from `uuid-simd@0.8.0` (`src/lib.rs`, `src/error.rs`, `src/spec.rs`,
// `src/parse.rs`, `src/format.rs`, `src/multiversion.rs`, `src/ext.rs`).

import { UuidError, UuidErrorKind, ParseResult } from "./error.cp";
import { AsciiCase } from "./spec.cp";
import { parseSimpleSimd, parseHyphenatedSimd, parseSimpleFallback, parseHyphenatedFallback } from "./parse.cp";
import { formatSimpleSimd, formatHyphenatedSimd, formatSimpleFallback, formatHyphenatedFallback } from "./format.cp";

export {
    UuidError,
    UuidErrorKind,
    ParseResult,
} from "./error.cp";

export {
    AsciiCase,
    LOWER_CHARSET,
    UPPER_CHARSET,
    UNHEX_TABLE,
    unhex,
    V128,
    V256,
    v256Or,
    u8x16x2Swizzle,
    i16x16SetLane7,
    i32x8SetLane7,
    i16x8GetLane7,
    i32x4GetLane3,
    encodeBytes16,
    DecodeAscii32Result,
    decodeAscii32,
} from "./spec.cp";

export {
    PARSE_HYPHENATED_SWIZZLE,
    parseSimpleFallback,
    parseHyphenatedFallback,
    parseSimpleSimd,
    parseHyphenatedSimd,
} from "./parse.cp";

export {
    FORMAT_HYPHENATED_SWIZZLE,
    FORMAT_HYPHENATED_DASH,
    formatSimpleFallback,
    formatHyphenatedFallback,
    formatSimpleSimd,
    formatHyphenatedSimd,
} from "./format.cp";

export {
    Uuid,
    Simple,
    Hyphenated,
    UuidParseResult,
} from "./ext.cp";

fn stripUrnPrefixOk(src: []const u8): bool {
    if (src.len < 9) {
        return false;
    }
    return src[0] == 'u'
        && src[1] == 'r'
        && src[2] == 'n'
        && src[3] == ':'
        && src[4] == 'u'
        && src[5] == 'u'
        && src[6] == 'i'
        && src[7] == 'd'
        && src[8] == ':';
}

/// Parses a UUID from arbitrary bytes.
///
/// Accepts:
/// - 32-byte simple hex (`67e5504410b1426f9247bb680e5fe0c8`)
/// - 36-byte hyphenated (`67e55044-10b1-426f-9247-bb680e5fe0c8`)
/// - 38-byte Microsoft GUID (`{67e55044-10b1-426f-9247-bb680e5fe0c8}`)
/// - 45-byte URN prefixed (`urn:uuid:67e55044-10b1-426f-9247-bb680e5fe0c8`)
pub fn parse(src: []const u8): ParseResult {
    const n = src.len;
    if (n == 32) {
        return parseSimpleSimd(src, 0);
    }
    if (n == 36) {
        return parseHyphenatedSimd(src, 0);
    }
    if (n == 38) {
        if (src[0] != '{' || src[37] != '}') {
            return ParseResult.failure(UuidErrorKind.InvalidSeparator);
        }
        return parseHyphenatedSimd(src, 1);
    }
    if (n == 45) {
        if (!stripUrnPrefixOk(src)) {
            return ParseResult.failure(UuidErrorKind.InvalidSeparator);
        }
        return parseHyphenatedSimd(src, 9);
    }
    return ParseResult.failure(UuidErrorKind.InvalidLength);
}

/// Parses a 32-byte simple UUID from arbitrary bytes (`uuid_simd::parse_simple`).
pub fn parseSimple(src: []const u8): ParseResult {
    if (src.len != 32) {
        return ParseResult.failure(UuidErrorKind.InvalidLength);
    }
    return parseSimpleSimd(src, 0);
}

/// Snake-case alias for `parseSimple`.
pub fn parse_simple(src: []const u8): ParseResult {
    return parseSimple(src);
}

/// Parses a 36-byte hyphenated UUID from arbitrary bytes (`uuid_simd::parse_hyphenated`).
pub fn parseHyphenated(src: []const u8): ParseResult {
    if (src.len != 36) {
        return ParseResult.failure(UuidErrorKind.InvalidLength);
    }
    return parseHyphenatedSimd(src, 0);
}

/// Snake-case alias for `parseHyphenated`.
pub fn parse_hyphenated(src: []const u8): ParseResult {
    return parseHyphenated(src);
}

/// Formats a 16-byte UUID into a 32-byte simple ASCII hex array (`uuid_simd::format_simple`).
pub fn formatSimple(src: [16]u8, case: AsciiCase): [32]u8 {
    return formatSimpleSimd(src, case);
}

/// Snake-case alias for `formatSimple`.
pub fn format_simple(src: [16]u8, case: AsciiCase): [32]u8 {
    return formatSimpleSimd(src, case);
}

/// Formats a 16-byte UUID into a 36-byte hyphenated ASCII hex array (`uuid_simd::format_hyphenated`).
pub fn formatHyphenated(src: [16]u8, case: AsciiCase): [36]u8 {
    return formatHyphenatedSimd(src, case);
}

/// Snake-case alias for `formatHyphenated`.
pub fn format_hyphenated(src: [16]u8, case: AsciiCase): [36]u8 {
    return formatHyphenatedSimd(src, case);
}

/// Compares a byte array slice with a string for equality.
pub fn bytesMatchStr(buf: []const u8, expected: string): bool {
    if (buf.len != expected.len) {
        return false;
    }
    let i: usize = 0;
    while (i < buf.len) {
        if (buf[i] != expected[i]) {
            return false;
        }
        i += 1;
    }
    return true;
}
