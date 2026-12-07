// Source: npm/split-on-first@4.0.0 (https://github.com/sindresorhus/split-on-first, MIT) | Upstream LOC: 38 -> CP LOC: 39 (102.6%)
const std = @import("std");
import { RegexLite } from "../../regex-lite/src/index.cp";

pub struct SplitPair {
    pub first: []const u8,
    pub rest: []const u8,
}

/// Split `input` on the first occurrence of literal `separator`.
/// Returns `null` if `input` or `separator` is empty or `separator` is not found.
pub fn splitOnFirst(input: []const u8, separator: []const u8): SplitPair? {
    if (input.len == 0 || separator.len == 0) {
        return null;
    }

    const idx = std.mem.indexOf(u8, input, separator) ?? return null;
    return SplitPair{
        first: input[0..idx],
        rest: input[idx + separator.len ..],
    };
}

/// Split `input` on the first match of regex `pattern` (via `regex-lite`).
/// Returns `null` if `input` is empty, `pattern` is invalid, or no match is found.
pub fn splitOnFirstRegex(input: []const u8, pattern: []const u8): SplitPair? {
    if (input.len == 0 || pattern.len == 0) {
        return null;
    }

    const re = RegexLite.compile(pattern);
    if (!re.isOk()) return null;
    const m = re.find(input);
    if (!m.matched) return null;
    return SplitPair{
        first: input[0..m.start],
        rest: input[m.end..],
    };
}
