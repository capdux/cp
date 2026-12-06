// Locale-aware integer parsing helpers, ported 1:1 from `num-format/src/parsing.rs`.

import { NumFormatError } from "./error.cp";
import { FormatSpec } from "./format.cp";

/// Result of parsing a formatted `i64`.
pub struct ParseI64Result {
    pub value: i64;
    pub err: NumFormatError;

    pub static fn ok(v: i64): ParseI64Result {
        return ParseI64Result { value: v, err: NumFormatError.none() };
    }

    pub static fn fail(err: NumFormatError): ParseI64Result {
        return ParseI64Result { value: 0, err: err };
    }

    pub fn isOk(): bool { return !_.err.isErr(); }
    pub fn isErr(): bool { return _.err.isErr(); }
}

/// Result of parsing a formatted `u64`.
pub struct ParseU64Result {
    pub value: u64;
    pub err: NumFormatError;

    pub static fn ok(v: u64): ParseU64Result {
        return ParseU64Result { value: v, err: NumFormatError.none() };
    }

    pub static fn fail(err: NumFormatError): ParseU64Result {
        return ParseU64Result { value: 0, err: err };
    }

    pub fn isOk(): bool { return !_.err.isErr(); }
    pub fn isErr(): bool { return _.err.isErr(); }
}

fn startsWithAt(haystack: []const u8, pos: usize, needle: []const u8): bool {
    if (needle.len == 0 || pos + needle.len > haystack.len) {
        return false;
    }
    let i: usize = 0;
    while (i < needle.len) {
        if (haystack[pos + i] != needle[i]) {
            return false;
        }
        i += 1;
    }
    return true;
}

/// Parses a locale-formatted signed 64-bit integer according to `spec`
/// (recognizing `spec.minusSign()`, `spec.plusSign()`, and `spec.separator()`).
pub fn parseFormattedI64(input: []const u8, spec: FormatSpec): ParseI64Result {
    if (input.len == 0) {
        return ParseI64Result.fail(NumFormatError.parseNumber(input));
    }
    let pos: usize = 0;
    let is_neg = false;
    let min_s = spec.minusSign();
    let plus_s = spec.plusSign();
    let sep_s = spec.separator();

    if (startsWithAt(input, pos, min_s)) {
        is_neg = true;
        pos += min_s.len;
    } else if (startsWithAt(input, pos, plus_s)) {
        pos += plus_s.len;
    }

    let acc: u64 = 0;
    let saw_digit = false;
    while (pos < input.len) {
        let b = input[pos];
        if (b >= '0' && b <= '9') {
            let d = (b - '0') as u64;
            acc = acc * 10 + d;
            saw_digit = true;
            pos += 1;
        } else if (sep_s.len > 0 && startsWithAt(input, pos, sep_s)) {
            pos += sep_s.len;
        } else {
            return ParseI64Result.fail(NumFormatError.parseNumber(input));
        }
    }
    if (!saw_digit) {
        return ParseI64Result.fail(NumFormatError.parseNumber(input));
    }
    if (is_neg) {
        if (acc == 9223372036854775808) {
            return ParseI64Result.ok(-9223372036854775807 - 1);
        }
        return ParseI64Result.ok(-(acc as i64));
    }
    return ParseI64Result.ok(acc as i64);
}

/// Parses a locale-formatted unsigned 64-bit integer according to `spec`.
pub fn parseFormattedU64(input: []const u8, spec: FormatSpec): ParseU64Result {
    if (input.len == 0) {
        return ParseU64Result.fail(NumFormatError.parseNumber(input));
    }
    let pos: usize = 0;
    let plus_s = spec.plusSign();
    let sep_s = spec.separator();
    if (startsWithAt(input, pos, plus_s)) {
        pos += plus_s.len;
    }
    let acc: u64 = 0;
    let saw_digit = false;
    while (pos < input.len) {
        let b = input[pos];
        if (b >= '0' && b <= '9') {
            acc = acc * 10 + ((b - '0') as u64);
            saw_digit = true;
            pos += 1;
        } else if (sep_s.len > 0 && startsWithAt(input, pos, sep_s)) {
            pos += sep_s.len;
        } else {
            return ParseU64Result.fail(NumFormatError.parseNumber(input));
        }
    }
    if (!saw_digit) {
        return ParseU64Result.fail(NumFormatError.parseNumber(input));
    }
    return ParseU64Result.ok(acc);
}
