// packages/regress/src/bytesearch.cp — Fast literal/byte search & MatchesIter (mirrors regress::bytesearch & startpredicate)
const std = @import("std");
import {
    Match,
    Range,
} from "./types.cp";
import {
    decodeUtf8At,
} from "./unicode.cp";
import {
    Regex,
} from "./vm.cp";

/// Find the first occurrence of `needle` in `haystack[start..]`, returning its index.
pub fn findByte(haystack: []const u8, start: usize, needle: u8): usize? {
    let i = start;
    while (i < haystack.len) {
        if (haystack[i] == needle) return i;
        i += 1;
    }
    return null;
}

/// Find the first occurrence of either `b1` or `b2` in `haystack[start..]`.
pub fn findByte2(haystack: []const u8, start: usize, b1: u8, b2: u8): usize? {
    let i = start;
    while (i < haystack.len) {
        const c = haystack[i];
        if (c == b1 or c == b2) return i;
        i += 1;
    }
    return null;
}

/// Find the first occurrence of `b1`, `b2`, or `b3` in `haystack[start..]`.
pub fn findByte3(haystack: []const u8, start: usize, b1: u8, b2: u8, b3: u8): usize? {
    let i = start;
    while (i < haystack.len) {
        const c = haystack[i];
        if (c == b1 or c == b2 or c == b3) return i;
        i += 1;
    }
    return null;
}

/// Find the first occurrence of `needle` substring in `haystack[start..]`.
pub fn findLiteral(haystack: []const u8, start: usize, needle: []const u8): usize? {
    if (needle.len == 0) return if (start <= haystack.len) start else null;
    if (start + needle.len > haystack.len) return null;
    const first = needle[0];
    const limit = haystack.len - needle.len;
    let i = start;
    while (i <= limit) {
        if (haystack[i] == first and std.mem.eql(u8, haystack[i..i + needle.len], needle)) {
            return i;
        }
        i += 1;
    }
    return null;
}

/// Find the first ASCII case-insensitive occurrence of `needle` in `haystack[start..]`.
pub fn findLiteralAsciiICase(haystack: []const u8, start: usize, needle: []const u8): usize? {
    if (needle.len == 0) return if (start <= haystack.len) start else null;
    if (start + needle.len > haystack.len) return null;
    const limit = haystack.len - needle.len;
    let i = start;
    while (i <= limit) {
        let matched = true;
        let j: usize = 0;
        while (j < needle.len) {
            if (asciiLower(haystack[i + j]) != asciiLower(needle[j])) {
                matched = false;
                break;
            }
            j += 1;
        }
        if (matched) return i;
        i += 1;
    }
    return null;
}

fn asciiLower(c: u8): u8 {
    return if (c >= 'A' and c <= 'Z') c + 32 else c;
}

/// 256-bit ASCII byte bitmap for fast start-predicate skipping (mirrors `regress::bytesearch::ByteBitmap`).
pub struct ByteBitmap {
    pub bits: [4]u64,

    pub static fn empty(): ByteBitmap {
        return ByteBitmap { bits: std.mem.zeroes([4]u64) };
    }

    pub fn set(*_, b: u8) {
        const word: usize = @as(usize, b >> 6);
        const bit: u6 = @intCast(b & 63);
        _.bits[word] |= (@as(u64, 1) << bit);
    }

    pub fn setRange(*_, lo: u8, hi: u8) {
        let c: usize = lo;
        while (c <= hi) {
            _.set(@intCast(c));
            c += 1;
        }
    }

    pub fn contains(b: u8): bool {
        const word: usize = @as(usize, b >> 6);
        const bit: u6 = @intCast(b & 63);
        return (_.bits[word] & (@as(u64, 1) << bit)) != 0;
    }

    /// Scan `haystack[start..]` for the first byte present in this bitmap.
    pub fn findFirst(haystack: []const u8, start: usize): usize? {
        let i = start;
        while (i < haystack.len) {
            if (_.contains(haystack[i])) return i;
            i += 1;
        }
        return null;
    }
}

/// Stateful iterator yielding all non-overlapping `Match`es of a `Regex` over a haystack
/// (mirrors `regress::Matches`).
pub struct MatchesIter {
    regex: *const Regex,
    text: []const u8,
    pos: usize,
    done: bool,

    pub static fn init(regex: *const Regex, text: []const u8): MatchesIter {
        return MatchesIter {
            regex: regex,
            text: text,
            pos: 0,
            done: false,
        };
    }

    pub fn next(*_): Match? {
        if (_.done or _.pos > _.text.len) return null;
        const m = _.regex.findFrom(_.text, _.pos) orelse {
            _.done = true;
            return null;
        };
        if (m.end() > m.start()) {
            _.pos = m.end();
        } else {
            if (_.pos >= _.text.len) {
                _.done = true;
            } else {
                if (decChar := decodeUtf8At(_.text, _.pos)) {
                    _.pos += decChar.len;
                } else {
                    _.done = true;
                }
            }
        }
        return m;
    }
}

/// Escape all ECMAScript regex metacharacters in `literal` so it matches verbatim.
pub fn escapeRegexLiteral(literal: []const u8, out: *std.ArrayListUnmanaged(u8), allocator: std.mem.Allocator): bool {
    let i: usize = 0;
    while (i < literal.len) {
        const c = literal[i];
        if (c == '\\' or c == '^' or c == '$' or c == '.' or c == '*' or c == '+'
            or c == '?' or c == '(' or c == ')' or c == '[' or c == ']'
            or c == '{' or c == '}' or c == '|')
        {
            out.append(allocator, '\\') catch return false;
        }
        out.append(allocator, c) catch return false;
        i += 1;
    }
    return true;
}

/// Expand a JS replacement template (`$&`, `$1`..`$9`, `$$`, `` $` ``, `$'`) using `match` and `haystack`.
pub fn expandReplacement(
    template: []const u8,
    haystack: []const u8,
    m: Match,
    out: *std.ArrayListUnmanaged(u8),
    allocator: std.mem.Allocator,
): bool {
    let i: usize = 0;
    while (i < template.len) {
        if (template[i] == '$' and i + 1 < template.len) {
            const next = template[i + 1];
            if (next == '$') {
                out.append(allocator, '$') catch return false;
                i += 2;
                continue;
            }
            if (next == '&') {
                out.appendSlice(allocator, m.asStr(haystack)) catch return false;
                i += 2;
                continue;
            }
            if (next == '`') {
                out.appendSlice(allocator, haystack[0..m.start()]) catch return false;
                i += 2;
                continue;
            }
            if (next == '\'') {
                out.appendSlice(allocator, haystack[m.end()..]) catch return false;
                i += 2;
                continue;
            }
            if (next >= '1' and next <= '9') {
                const gIdx: usize = @as(usize, next - '0');
                if (gs := m.groupStr(gIdx, haystack)) {
                    out.appendSlice(allocator, gs) catch return false;
                }
                i += 2;
                continue;
            }
        }
        out.append(allocator, template[i]) catch return false;
        i += 1;
    }
    return true;
}
