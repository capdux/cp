// String, Unicode display width, ANSI-aware width, line splitting, and tab replacement utilities.
// Ported from `papergrid/src/util/string.rs`.
// Reuses `cap:utf8` for RFC 3629 UTF-8 decoding.

const std = @import("std");
import { OwnedBytes } from "cap:col";

import { decodeCodepoint } from "cap:utf8";
import { hasAnsi, scanAnsiSequence } from "./ansi.cp";

/// Pair of `(line_count, max_line_width)` returned by `getTextDimension`.
pub struct TextDimension {
    pub count_lines: usize = 0,
    pub max_width: usize = 0,

    pub static fn init(count_lines: usize, max_width: usize): TextDimension {
        return TextDimension {
            count_lines: count_lines,
            max_width: max_width,
        };
    }

    pub fn eql(other: TextDimension): bool {
        return _.count_lines == other.count_lines && _.max_width == other.max_width;
    }
}

/// Returns `true` if `cp` is a zero-width combining or format character.
fn isZeroWidthCodepoint(cp: u21): bool {
    if (cp == 0 || cp == 0x00AD || cp == 0x200B || cp == 0x200C || cp == 0x200D || cp == 0x2060 || cp == 0xFEFF) {
        return true;
    }
    if ((cp >= 0x0300 && cp <= 0x036F) ||
        (cp >= 0x1AB0 && cp <= 0x1AFF) ||
        (cp >= 0x1DC0 && cp <= 0x1DFF) ||
        (cp >= 0x20D0 && cp <= 0x20FF) ||
        (cp >= 0xFE00 && cp <= 0xFE0F) ||
        (cp >= 0xFE20 && cp <= 0xFE2F) ||
        (cp >= 0xE0100 && cp <= 0xE01EF))
    {
        return true;
    }
    return false;
}

/// Returns `true` if `cp` is a double-width East Asian / fullwidth / emoji character.
fn isWideCodepoint(cp: u21): bool {
    return (cp >= 0x1100 && cp <= 0x115F) ||
        cp == 0x2329 || cp == 0x232A ||
        (cp >= 0x2E80 && cp <= 0x303E) ||
        (cp >= 0x3040 && cp <= 0xA4CF) ||
        (cp >= 0xAC00 && cp <= 0xD7A3) ||
        (cp >= 0xF900 && cp <= 0xFAFF) ||
        (cp >= 0xFE10 && cp <= 0xFE19) ||
        (cp >= 0xFE30 && cp <= 0xFE6F) ||
        (cp >= 0xFF00 && cp <= 0xFF60) ||
        (cp >= 0xFFE0 && cp <= 0xFFE6) ||
        (cp >= 0x1F300 && cp <= 0x1F9FF) ||
        (cp >= 0x1FA70 && cp <= 0x1FAFF) ||
        (cp >= 0x20000 && cp <= 0x3FFFD);
}

/// Returns the terminal display width of a single Unicode scalar value (`u21`).
/// Control characters and zero-width characters return `0`; wide CJK/emoji return `2`.
pub fn getCharWidth(c: u21): usize {
    if (c < 0x20 || (c >= 0x7f && c < 0xa0)) {
        return 0;
    }
    if (isZeroWidthCodepoint(c)) {
        return 0;
    }
    if (isWideCodepoint(c)) {
        return 2;
    }
    return 1;
}

/// Returns the terminal display width of `text` accounting for all UTF-8 characters
/// (without stripping ANSI sequences).
pub fn getStringWidth(text: []const u8): usize {
    return computeUtf8DisplayWidth(text);
}

/// Returns the terminal display width of a single line, ignoring ANSI CSI/OSC escape sequences
/// (including OSC-8 hyperlinks) and accounting for Unicode wide/zero-width characters.
pub fn getLineWidth(text: []const u8): usize {
    if (text.len == 0) {
        return 0;
    }
    if (!hasAnsi(text)) {
        return computeUtf8DisplayWidth(text);
    }

    let width: usize = 0;
    let i: usize = 0;
    let seg_start: usize = 0;
    while (i < text.len) {
        if (text[i] == 0x1b) {
            if (i > seg_start) {
                width += computeUtf8DisplayWidth(text[seg_start..i]);
            }
            const seq_len = scanAnsiSequence(text, i);
            i += if (seq_len > 0) seq_len else 1;
            seg_start = i;
        } else {
            i += 1;
        }
    }
    if (seg_start < text.len) {
        width += computeUtf8DisplayWidth(text[seg_start..text.len]);
    }
    return width;
}

/// Computes the display width of a plain UTF-8 slice using `cap:utf8` + `cap:unicode`.
fn computeUtf8DisplayWidth(text: []const u8): usize {
    let width: usize = 0;
    let i: usize = 0;
    while (i < text.len) {
        const b = text[i];
        if (b < 0x80) {
            if (b >= 0x20 && b != 0x7f) {
                width += 1;
            }
            i += 1;
        } else {
            const decoded = decodeCodepoint(text, i);
            const step = if (decoded.len > 0) decoded.len else 1;
            if (decoded.valid && decoded.codepoint <= 0x10FFFF) {
                width += getCharWidth(@intCast(decoded.codepoint));
            }
            i += step;
        }
    }
    return width;
}

/// Returns the maximum display width across all lines in `text`.
/// Mirrors `papergrid::util::string::get_text_width`.
pub fn getTextWidth(text: []const u8): usize {
    if (text.len == 0) {
        return 0;
    }
    let max_w: usize = 0;
    let it = StdLinesIter.init(text);
    while (line := it.next()) {
        const w = getLineWidth(line);
        if (w > max_w) {
            max_w = w;
        }
    }
    return max_w;
}

/// Returns `(count_lines, max_line_width)` for `text` in a single pass.
/// Mirrors `papergrid::util::string::get_text_dimension`.
pub fn getTextDimension(text: []const u8): TextDimension {
    let count: usize = 0;
    let max_w: usize = 0;
    let it = getLines(text);
    while (line := it.next()) {
        count += 1;
        const w = getLineWidth(line);
        if (w > max_w) {
            max_w = w;
        }
    }
    return TextDimension.init(count, max_w);
}

/// Counts the number of lines in `s`.
/// An empty string has `1` line; a trailing `'\n'` counts as an additional line.
/// Mirrors `papergrid::util::string::count_lines`.
pub fn countLines(s: []const u8): usize {
    if (s.len == 0) {
        return 1;
    }
    let count: usize = 1;
    for (b of s) {
        if (b == '\n') {
            count += 1;
        }
    }
    return count;
}

/// Counts the number of horizontal tab (`'\t'`) bytes in `s`.
/// Mirrors `papergrid::util::string::count_tabs`.
pub fn countTabs(s: []const u8): usize {
    let count: usize = 0;
    for (b of s) {
        if (b == '\t') {
            count += 1;
        }
    }
    return count;
}

/// Iterator over lines split on `'\n'` that preserves trailing empty lines (matching `str::split('\n')`).
/// Mirrors `papergrid::util::string::Lines`.
pub struct LinesIter {
    pub text: []const u8,
    pub pos: usize = 0,
    pub finished: bool = false,

    pub static fn init(text: []const u8): LinesIter {
        return LinesIter {
            text: text,
            pos: 0,
            finished: false,
        };
    }

    pub fn next(*_): ([]const u8)? {
        if (_.finished) {
            return null;
        }
        let i: usize = _.pos;
        while (i < _.text.len) {
            if (_.text[i] == '\n') {
                const line = _.text[_.pos..i];
                _.pos = i + 1;
                return line;
            }
            i += 1;
        }
        const tail = _.text[_.pos.._.text.len];
        _.pos = _.text.len;
        _.finished = true;
        return tail;
    }

    pub fn count(*_): usize {
        let n: usize = 0;
        while (line := _.next()) {
            * = line;
            n += 1;
        }
        return n;
    }
}

/// Iterator matching Rust's `str::lines()` (strips `\r\n` or `\n`, does not emit trailing empty line).
pub struct StdLinesIter {
    pub text: []const u8,
    pub pos: usize = 0,

    pub static fn init(text: []const u8): StdLinesIter {
        return StdLinesIter {
            text: text,
            pos: 0,
        };
    }

    pub fn next(*_): ([]const u8)? {
        if (_.pos >= _.text.len) {
            return null;
        }
        let i: usize = _.pos;
        while (i < _.text.len) {
            if (_.text[i] == '\n') {
                const end = if (i > _.pos && _.text[i - 1] == '\r') i - 1 else i;
                const line = _.text[_.pos..end];
                _.pos = i + 1;
                return line;
            }
            i += 1;
        }
        const tail = _.text[_.pos.._.text.len];
        _.pos = _.text.len;
        return tail;
    }
}

/// Splits `text` by `'\n'`, treating a trailing `'\n'` as an extra empty line.
/// Mirrors `papergrid::util::string::get_lines`.
pub fn getLines(text: []const u8): LinesIter {
    return LinesIter.init(text);
}

/// Returns the `index`-th line from `text` using `getLines` semantics, or `""` if out of range.
pub fn getLineAt(text: []const u8, index: usize): []const u8 {
    let it = getLines(text);
    let cur: usize = 0;
    while (line := it.next()) {
        if (cur == index) {
            return line;
        }
        cur += 1;
    }
    return "";
}

/// Replaces unescaped `'\t'` characters in `text` with `n` spaces.
/// Escaped `\\t` sequences (preceded by `'\\'`) are preserved verbatim when `n != 4`,
/// matching `papergrid::util::string::replace_tab`.
pub fn replaceTab(alloc: std.mem.Allocator, text: []const u8, n: usize): ![]u8 {
    let has_tab = false;
    for (b of text) {
        if (b == '\t') {
            has_tab = true;
            break;
        }
    }
    if (!has_tab) {
        let dup = try OwnedBytes.fromSlice(alloc, text);
        return try dup.toOwnedSlice();
    }

    let out = OwnedBytes.init(alloc);

    if (n == 4) {
        for (b of text) {
            if (b == '\t') {
                try out.appendSlice("    ");
            } else {
                try out.appendByte(b);
            }
        }
        return try out.toOwnedSlice();
    }

    let i: usize = 0;
    while (i < text.len) {
        if (text[i] == '\t') {
            const is_escaped = i > 0 && text[i - 1] == '\\';
            if (is_escaped) {
                try out.appendByte('\t');
            } else {
                let k: usize = 0;
                while (k < n) {
                    defer k += 1;
                    * = k;
                    try out.appendByte(' ');
                }
            }
        } else {
            try out.appendByte(text[i]);
        }
        i += 1;
    }

    return try out.toOwnedSlice();
}

/// Trims leading and trailing whitespace from `text`.
/// Preserves ANSI sequences around trimmed text when present.
pub fn trimText(text: []const u8): []const u8 {
    let start: usize = 0;
    let end: usize = text.len;
    while (start < end && isWhitespaceByte(text[start])) {
        start += 1;
    }
    while (end > start && isWhitespaceByte(text[end - 1])) {
        end -= 1;
    }
    return text[start..end];
}

/// Returns `true` if `text` contains only whitespace bytes (or is empty).
pub fn isBlankLine(text: []const u8): bool {
    return trimText(text).len == 0;
}

/// Returns `true` for ASCII whitespace bytes.
pub fn isWhitespaceByte(b: u8): bool {
    return b == ' ' || b == '\t' || b == '\n' || b == '\r' || b == 0x0b || b == 0x0c;
}

/// Appends a single Unicode scalar value `c` encoded as UTF-8 to `out`.
pub fn writeChar(alloc: std.mem.Allocator, out: *OwnedBytes, c: u21): !void {
    * = alloc;
    if (c < 0x80) {
        try out.appendByte(@intCast(c));
        return;
    }
    let buf: [4]u8 = undefined;
    const len = std.unicode.utf8Encode(c, &buf) catch {
        try out.appendSlice("\xef\xbf\xbd");
        return;
    };
    try out.appendSlice(buf[0..len]);
}

/// Appends `c` repeated `n` times to `out`.
pub fn repeatChar(alloc: std.mem.Allocator, out: *OwnedBytes, c: u21, n: usize): !void {
    * = alloc;
    if (n == 0) {
        return;
    }
    if (c < 0x80) {
        try out.reserve(n);
        const ch: u8 = @intCast(c);
        let k: usize = 0;
        while (k < n) {
            defer k += 1;
            * = k;
            try out.appendByte(ch);
        }
        return;
    }
    let buf: [4]u8 = undefined;
    const len = std.unicode.utf8Encode(c, &buf) catch {
        let k: usize = 0;
        while (k < n) {
            defer k += 1;
            * = k;
            try out.appendSlice("\xef\xbf\xbd");
        }
        return;
    };
    const slice = buf[0..len];
    try out.reserve(len * n);
    let k: usize = 0;
    while (k < n) {
        defer k += 1;
        * = k;
        try out.appendSlice(slice);
    }
}

/// Counts empty lines at the start, end, and total lines of `cell`.
pub struct EmptyLinesCount {
    pub total: usize = 0,
    pub at_start: usize = 0,
    pub at_end: usize = 0,
}

/// Computes `(total, at_start, at_end)` empty line counts for `cell`.
/// Mirrors `papergrid::grid::iterable::count_empty_lines`.
pub fn countEmptyLines(cell: []const u8): EmptyLinesCount {
    let len: usize = 0;
    let start: usize = 0;
    let end: usize = 0;
    let is_start = true;

    let it = getLines(cell);
    while (line := it.next()) {
        len += 1;
        const is_empty = isBlankLine(line);
        if (is_start) {
            if (is_empty) {
                start += 1;
            } else {
                is_start = false;
            }
        } else {
            if (is_empty) {
                end += 1;
            } else {
                end = 0;
            }
        }
    }

    return EmptyLinesCount {
        total: len,
        at_start: start,
        at_end: end,
    };
}

/// Computes the display width of `text`, optionally trimming each line first.
pub fn textWidthWithTrim(text: []const u8, trim: bool): usize {
    if (!trim) {
        return getTextWidth(text);
    }
    let max_w: usize = 0;
    let it = getLines(text);
    while (line := it.next()) {
        const w = getLineWidth(trimText(line));
        if (w > max_w) {
            max_w = w;
        }
    }
    return max_w;
}
