// Source: npm/enabled@2.0.0 (https://github.com/3rd-Eden/enabled, MIT) | Upstream LOC: 34 -> CP LOC: 91 (267.6%)
// Pure CP 1:1 port of enabled: check if a certain debug flag/namespace is enabled.

const std = @import("std");

/// Returns true if byte `ch` is a delimiter in `[\s,]+` (whitespace or comma).
fn isDelimiter(ch: u8): bool {
    return ch == ',' or ch == ' ' or ch == '\t' or ch == '\n' or ch == '\r' or ch == 0x0b or ch == 0x0c;
}

/// Matches `text` against a pattern where `*` matches any sequence of characters
/// (matching upstream `^` + `variable.replace('*', '.*?')` + `$` semantics).
/// Supports arbitrary wildcard occurrences cleanly without regex heap allocation.
pub fn matchPattern(pattern: []const u8, text: []const u8): bool {
    let pi: usize = 0;
    let ti: usize = 0;
    let star_idx: usize? = null;
    let match_idx: usize = 0;

    while (ti < text.len) {
        if (pi < pattern.len and pattern[pi] == text[ti]) {
            pi += 1;
            ti += 1;
        } else if (pi < pattern.len and pattern[pi] == '*') {
            star_idx = pi;
            match_idx = ti;
            pi += 1;
        } else if (star_idx != null) {
            pi = star_idx.? + 1;
            match_idx += 1;
            ti = match_idx;
        } else {
            return false;
        }
    }

    while (pi < pattern.len and pattern[pi] == '*') {
        pi += 1;
    }

    return pi == pattern.len;
}

/// Checks if a given namespace is allowed by the given variable.
///
/// The `variable` string is split on whitespace or commas (`[\s,]+`).
/// Entries prefixed with `-` explicitly disable matching namespaces;
/// entries without `-` enable matching namespaces. `*` acts as a wildcard.
///
/// @param name Namespace that should be tested.
/// @param variable Comma- or whitespace-separated debug flag specification.
/// @returns `true` if `name` is enabled, `false` otherwise.
pub fn enabled(name: []const u8, variable: []const u8): bool {
    if (variable.len == 0) {
        return false;
    }

    let pos: usize = 0;
    while (pos < variable.len) {
        // Skip leading delimiters
        while (pos < variable.len and isDelimiter(variable[pos])) {
            pos += 1;
        }
        if (pos >= variable.len) {
            break;
        }

        const start = pos;
        while (pos < variable.len and !isDelimiter(variable[pos])) {
            pos += 1;
        }

        const token = variable[start..pos];
        if (token.len == 0) {
            continue;
        }

        if (token[0] == '-') {
            if (matchPattern(token[1..], name)) {
                return false;
            }
            continue;
        }

        if (matchPattern(token, name)) {
            return true;
        }
    }

    return false;
}
