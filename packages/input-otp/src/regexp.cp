const std = @import("std");

pub const REGEXP_ONLY_DIGITS: []const u8 = "^\\d+$";
pub const REGEXP_ONLY_CHARS: []const u8 = "^[a-zA-Z]+$";
pub const REGEXP_ONLY_DIGITS_AND_CHARS: []const u8 = "^[a-zA-Z0-9]+$";

pub const PatternMatcher = struct {
    pub pattern: []const u8,
    pub enabled: bool,

    pub static fn none(): PatternMatcher {
        return PatternMatcher{ pattern: "", enabled: false };
    }

    pub static fn fromPattern(pat: []const u8): PatternMatcher {
        if (pat.len == 0) return PatternMatcher.none();
        return PatternMatcher{ pattern: pat, enabled: true };
    }

    pub fn testValue(value: []const u8): bool {
        if (!_.enabled) return true;
        return matchesRegexPattern(_.pattern, value);
    }
};

fn isAsciiDigit(c: u8): bool {
    return c >= '0' && c <= '9';
}

fn isAsciiAlpha(c: u8): bool {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
}

fn isAsciiAlnum(c: u8): bool {
    return isAsciiDigit(c) || isAsciiAlpha(c);
}

fn matchesCharClass(cls: []const u8, c: u8): bool {
    let i: usize = 0;
    let negated = false;
    if (cls.len > 0 && cls[0] == '^') {
        negated = true;
        i = 1;
    }
    let matched = false;
    while (i < cls.len) {
        if (cls[i] == '\\' && i + 1 < cls.len) {
            const esc = cls[i + 1];
            if (esc == 'd' && isAsciiDigit(c)) matched = true;
            if (esc == 'w' && (isAsciiAlnum(c) || c == '_')) matched = true;
            if (esc == 's' && (c == ' ' || c == '\t' || c == '\n' || c == '\r')) matched = true;
            if (esc != 'd' && esc != 'w' && esc != 's' && c == esc) matched = true;
            i += 2;
        } else if (i + 2 < cls.len && cls[i + 1] == '-') {
            const lo = cls[i];
            const hi = cls[i + 2];
            if (c >= lo && c <= hi) matched = true;
            i += 3;
        } else {
            if (c == cls[i]) matched = true;
            i += 1;
        }
    }
    return if (negated) !matched else matched;
}

pub fn matchesRegexPattern(pattern: []const u8, value: []const u8): bool {
    if (pattern.len == 0) return true;
    if (std.mem.eql(u8, pattern, REGEXP_ONLY_DIGITS)) {
        if (value.len == 0) return false;
        for (c of value) {
            if (!isAsciiDigit(c)) return false;
        }
        return true;
    }
    if (std.mem.eql(u8, pattern, REGEXP_ONLY_CHARS)) {
        if (value.len == 0) return false;
        for (c of value) {
            if (!isAsciiAlpha(c)) return false;
        }
        return true;
    }
    if (std.mem.eql(u8, pattern, REGEXP_ONLY_DIGITS_AND_CHARS)) {
        if (value.len == 0) return false;
        for (c of value) {
            if (!isAsciiAlnum(c)) return false;
        }
        return true;
    }
    // Generic anchored character-class pattern: ^[...]+$ or ^[...]*$
    let inner = pattern;
    if (inner.len > 0 && inner[0] == '^') inner = inner[1..];
    if (inner.len > 0 && inner[inner.len - 1] == '$') inner = inner[0..(inner.len - 1)];
    if (inner.len >= 4 && inner[0] == '[') {
        const last = inner[inner.len - 1];
        const quant = (last == '+' || last == '*');
        const endBracket = if (quant) inner.len - 2 else inner.len - 1;
        if (inner[endBracket] == ']') {
            const cls = inner[1..endBracket];
            if (last == '+' && value.len == 0) return false;
            if (!quant && value.len != 1) return false;
            for (c of value) {
                if (!matchesCharClass(cls, c)) return false;
            }
            return true;
        }
    }
    return std.mem.indexOf(u8, value, inner) != null;
}
