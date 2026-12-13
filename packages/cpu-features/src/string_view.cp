// cpu-features::string_view — Zero-allocation StringView & StackLineReader (ported from google/cpu_features)
const std = @import("std");

/// Non-owning byte slice view matching `cpu_features::StringView`.
pub struct CpuStringView {
    pub data: []const u8,

    pub static fn empty(): CpuStringView {
        return CpuStringView{ data: "" };
    }

    pub static fn fromSlice(s: []const u8): CpuStringView {
        return CpuStringView{ data: s };
    }

    pub fn len(): usize {
        return _.data.len;
    }

    pub fn isEmpty(): bool {
        return _.data.len == 0;
    }

    pub fn front(): u8? {
        if (_.data.len == 0) return null;
        return _.data[0];
    }

    pub fn back(): u8? {
        if (_.data.len == 0) return null;
        return _.data[_.data.len - 1];
    }

    pub fn popFront(count: usize): CpuStringView {
        if (count >= _.data.len) return CpuStringView.empty();
        return CpuStringView{ data: _.data[count..] };
    }

    pub fn popBack(count: usize): CpuStringView {
        if (count >= _.data.len) return CpuStringView.empty();
        return CpuStringView{ data: _.data[0 .. _.data.len - count] };
    }

    pub fn keepFront(count: usize): CpuStringView {
        if (count >= _.data.len) return CpuStringView{ data: _.data };
        return CpuStringView{ data: _.data[0..count] };
    }

    pub fn trimWhitespace(): CpuStringView {
        return CpuStringView{ data: std.mem.trim(u8, _.data, " \t\r\n") };
    }

    pub fn isEqual(other: []const u8): bool {
        return std.mem.eql(u8, _.data, other);
    }

    pub fn hasPrefix(prefix: []const u8): bool {
        return std.mem.startsWith(u8, _.data, prefix);
    }

    pub fn hasSuffix(suffix: []const u8): bool {
        return std.mem.endsWith(u8, _.data, suffix);
    }

    pub fn indexOfChar(c: u8): usize? {
        let i: usize = 0;
        while (i < _.data.len) : (i += 1) {
            if (_.data[i] == c) return i;
        }
        return null;
    }

    pub fn indexOf(sub: []const u8): usize? {
        return std.mem.indexOf(u8, _.data, sub);
    }

    /// Check whether `word` appears as a whitespace-delimited token (`CpuFeatures_StringView_HasWord`).
    pub fn hasWord(word: []const u8, separator: u8): bool {
        if (word.len == 0 or _.data.len < word.len) return false;
        let pos: usize = 0;
        while (pos + word.len <= _.data.len) {
            let found = std.mem.indexOfPos(u8, _.data, pos, word);
            if (idx := found) {
                let left_ok = (idx == 0) or (_.data[idx - 1] == separator);
                let end = idx + word.len;
                let right_ok = (end == _.data.len) or (_.data[end] == separator);
                if (left_ok and right_ok) return true;
                pos = idx + 1;
            } else {
                break;
            }
        }
        return false;
    }

    /// Parse a non-negative decimal or `0x` hex integer (`CpuFeatures_StringView_ParsePositiveNumber`).
    pub fn parsePositiveNumber(): i64? {
        let trimmed = _.trimWhitespace().data;
        if (trimmed.len == 0) return null;
        if (trimmed.len > 2 and trimmed[0] == '0' and (trimmed[1] == 'x' or trimmed[1] == 'X')) {
            return parseHexDigits(trimmed[2..]);
        }
        return parseDecDigits(trimmed);
    }
}

fn parseDecDigits(s: []const u8): i64? {
    if (s.len == 0) return null;
    let acc: i64 = 0;
    for (b of s) {
        if (b < '0' or b > '9') return null;
        acc = acc * 10 + @as(i64, b - '0');
    }
    return acc;
}

fn parseHexDigits(s: []const u8): i64? {
    if (s.len == 0) return null;
    let acc: i64 = 0;
    for (b of s) {
        let d: i64 = 0;
        if (b >= '0' and b <= '9') {
            d = @as(i64, b - '0');
        } else if (b >= 'a' and b <= 'f') {
            d = @as(i64, b - 'a' + 10);
        } else if (b >= 'A' and b <= 'F') {
            d = @as(i64, b - 'A' + 10);
        } else {
            return null;
        }
        acc = (acc << 4) | d;
    }
    return acc;
}

/// Parsed `key : value` pair from `/proc/cpuinfo` (`CpuFeatures_StringView_GetAttributeKeyValue`).
pub struct KeyValuePair {
    pub key: CpuStringView,
    pub value: CpuStringView,
}

/// Split a `/proc/cpuinfo` line on its first `:` into trimmed key and value views.
pub fn parseAttributeKeyValue(line: []const u8): KeyValuePair? {
    let view = CpuStringView.fromSlice(line);
    let colon = view.indexOfChar(':') orelse return null;
    let k = CpuStringView.fromSlice(line[0..colon]).trimWhitespace();
    let v = CpuStringView.fromSlice(line[colon + 1 ..]).trimWhitespace();
    return KeyValuePair{ key: k, value: v };
}

/// Copy a `CpuStringView` into a fixed byte buffer with NUL termination (`CopyString`).
pub fn copyViewToBuf(src: CpuStringView, dst: []u8): usize {
    if (dst.len == 0) return 0;
    let max_copy = dst.len - 1;
    let n = if (src.data.len < max_copy) src.data.len else max_copy;
    if (n > 0) @memcpy(dst[0..n], src.data[0..n]);
    dst[n] = 0;
    return n;
}

/// Stack-allocated line iterator over an in-memory buffer (`StackLineReader`).
pub struct StackLineReader {
    pub content: []const u8,
    pub pos: usize,
    pub line_number: usize,

    pub static fn init(content: []const u8): StackLineReader {
        return StackLineReader{
            content: content,
            pos: 0,
            line_number: 0,
        };
    }

    pub fn nextLine(*_): CpuStringView? {
        if (_.pos >= _.content.len) return null;
        let start = _.pos;
        while (_.pos < _.content.len and _.content[_.pos] != '\n') : (_.pos += 1) {}
        let end = _.pos;
        if (_.pos < _.content.len and _.content[_.pos] == '\n') {
            _.pos += 1;
        }
        if (end > start and _.content[end - 1] == '\r') {
            end -= 1;
        }
        _.line_number += 1;
        return CpuStringView.fromSlice(_.content[start..end]);
    }

    pub fn reset(*_) {
        _.pos = 0;
        _.line_number = 0;
    }

    pub fn isEof(): bool {
        return _.pos >= _.content.len;
    }
}
