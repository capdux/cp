// Simple string matchers for release files, lsb_release, and sw_vers output
// 1:1 port of crates.io/os_info@3.15.0 src/matcher.rs

const std = @import("std");
import { trim, trimStart, startsWith, isSpace } from "cap:ascii";

/// Matcher strategy kind.
pub enum MatcherKind {
    /// Considers the entire string (trimmed) to be the match.
    AllTrimmed,
    /// After finding `pattern` followed by whitespace, returns the following word.
    PrefixedWord,
    /// Same as `PrefixedWord`, but only if the word is a valid version token.
    PrefixedVersion,
    /// Searches line-by-line for `KEY=VALUE`, stripping surrounding quotes and whitespace.
    KeyValue,
}

/// String matcher mirroring `os_info::matcher::Matcher`.
pub struct Matcher {
    kind: MatcherKind,
    pattern: []const u8 = "",

    pub static fn allTrimmed(): Matcher {
        return Matcher { kind: .AllTrimmed };
    }

    pub static fn prefixedWord(prefix: []const u8): Matcher {
        return Matcher { kind: .PrefixedWord, pattern: prefix };
    }

    pub static fn prefixedVersion(prefix: []const u8): Matcher {
        return Matcher { kind: .PrefixedVersion, pattern: prefix };
    }

    pub static fn keyValue(key: []const u8): Matcher {
        return Matcher { kind: .KeyValue, pattern: key };
    }

    /// Finds the matched slice inside `input`, or `null` if not found.
    pub fn find(input: []const u8): ([]const u8)? {
        switch (_.kind) {
            .AllTrimmed => return trim(input),
            .PrefixedWord => return findPrefixedWord(input, _.pattern),
            .PrefixedVersion => {
                if (w := findPrefixedWord(input, _.pattern)) {
                    if (isValidVersion(w)) return w;
                }
                return null;
            },
            .KeyValue => return findByKey(input, _.pattern),
        }
    }
}

/// Trims leading and trailing quotes (`"`) and ASCII whitespace.
fn trimQuotesAndSpace(s: []const u8): []const u8 {
    let start: usize = 0;
    let end: usize = s.len;
    while (start < end && (s[start] == '"' || isSpace(s[start]))) {
        start += 1;
    }
    while (end > start && (s[end - 1] == '"' || isSpace(s[end - 1]))) {
        end -= 1;
    }
    return s[start..end];
}

/// Searches `input` line-by-line for `<key>=<value>`, returning trimmed/unquoted value.
pub fn findByKey(input: []const u8, key: []const u8): ([]const u8)? {
    let lines = std.mem.splitScalar(u8, input, '\n');
    while (raw_line := lines.next()) {
        const line = if (raw_line.len > 0 && raw_line[raw_line.len - 1] == '\r')
            raw_line[0 .. raw_line.len - 1]
        else
            raw_line;
        if (line.len > key.len && startsWith(line, key) && line[key.len] == '=') {
            return trimQuotesAndSpace(line[key.len + 1 ..]);
        }
    }
    return null;
}

/// Finds `prefix` in `input`, skips following whitespace, and returns the next whitespace-delimited word.
pub fn findPrefixedWord(input: []const u8, prefix: []const u8): ([]const u8)? {
    const idx = std.mem.indexOf(u8, input, prefix) ?? return null;
    const after = trimStart(input[idx + prefix.len ..]);
    let word_end: usize = 0;
    while (word_end < after.len && !isSpace(after[word_end])) {
        word_end += 1;
    }
    return after[0..word_end];
}

/// Validates that a version token does not start or end with `.`.
pub fn isValidVersion(word: []const u8): bool {
    if (word.len == 0) return false;
    return word[0] != '.' && word[word.len - 1] != '.';
}
