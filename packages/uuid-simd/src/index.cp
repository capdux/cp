// Source: crates.io/uuid-simd@0.8.0 (https://github.com/Nugine/simd, MIT) | Upstream LOC: 785 -> CP LOC: 681 (86.8%)
const std = @import("std");
import { UuidError, UuidErrorKind, ParseResult } from "./error.cp";
import { AsciiCase } from "./spec.cp";
import { parseSimpleSimd, parseHyphenatedSimd } from "./parse.cp";
import { formatSimpleSimd, formatHyphenatedSimd } from "./format.cp";

export { UuidError, UuidErrorKind, ParseResult } from "./error.cp";
export {
    AsciiCase, LOWER_CHARSET, UPPER_CHARSET, UNHEX_TABLE, unhex,
    V128, V256, v256Or, u8x16x2Swizzle, i16x16SetLane7, i32x8SetLane7,
    i16x8GetLane7, i32x4GetLane3, encodeBytes16, DecodeAscii32Result, decodeAscii32,
} from "./spec.cp";
export { PARSE_HYPHENATED_SWIZZLE, parseSimpleFallback, parseHyphenatedFallback, parseSimpleSimd, parseHyphenatedSimd } from "./parse.cp";
export { FORMAT_HYPHENATED_SWIZZLE, FORMAT_HYPHENATED_DASH, formatSimpleFallback, formatHyphenatedFallback, formatSimpleSimd, formatHyphenatedSimd } from "./format.cp";
export { Uuid, Simple, Hyphenated, UuidParseResult } from "./ext.cp";

pub fn parse(src: []const u8): ParseResult {
    if (src.len == 32) return parseSimpleSimd(src, 0);
    if (src.len == 36) return parseHyphenatedSimd(src, 0);
    if (src.len == 38) {
        if (src[0] != '{' || src[37] != '}') return ParseResult.failure(UuidErrorKind.InvalidSeparator);
        return parseHyphenatedSimd(src, 1);
    }
    if (src.len == 45) {
        if (!std.mem.startsWith(u8, src, "urn:uuid:")) return ParseResult.failure(UuidErrorKind.InvalidSeparator);
        return parseHyphenatedSimd(src, 9);
    }
    return ParseResult.failure(UuidErrorKind.InvalidLength);
}

pub fn parseSimple(src: []const u8): ParseResult {
    if (src.len != 32) return ParseResult.failure(UuidErrorKind.InvalidLength);
    return parseSimpleSimd(src, 0);
}
pub fn parse_simple(src: []const u8): ParseResult { return parseSimple(src); }

pub fn parseHyphenated(src: []const u8): ParseResult {
    if (src.len != 36) return ParseResult.failure(UuidErrorKind.InvalidLength);
    return parseHyphenatedSimd(src, 0);
}
pub fn parse_hyphenated(src: []const u8): ParseResult { return parseHyphenated(src); }

pub fn formatSimple(src: [16]u8, case: AsciiCase): [32]u8 { return formatSimpleSimd(src, case); }
pub fn format_simple(src: [16]u8, case: AsciiCase): [32]u8 { return formatSimpleSimd(src, case); }
pub fn formatHyphenated(src: [16]u8, case: AsciiCase): [36]u8 { return formatHyphenatedSimd(src, case); }
pub fn format_hyphenated(src: [16]u8, case: AsciiCase): [36]u8 { return formatHyphenatedSimd(src, case); }
pub fn bytesMatchStr(buf: []const u8, expected: string): bool { return std.mem.eql(u8, buf, expected); }
