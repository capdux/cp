// Utility primitives for `tabled`: UTF-8 / ANSI-aware string slicing, width measurement,
// word splitting, line manipulation, UTF-8 writer, `EitherString`, and `LayoutIterator`.
// Ported from `tabled/src/util/{mod.rs, string.rs, utf8_writer.rs}`,
// `tabled/src/iter/layout_iterator.rs`, and `tabled/src/grid/records/into_records/either_string.rs`.

const std = @import("std");
import { OwnedBytes } from "cap:col";

import {
    ANSI_RESET,
    ANSIBuf,
    ANSIStr,
    containsAnsi,
    countLines,
    countTabs,
    getCharWidth,
    getLineAt,
    getLineWidth,
    getLines,
    getStringWidth,
    getTextDimension,
    getTextWidth,
    hasAnsi,
    parseAnsiColorSlices,
    replaceTab,
    scanAnsiSequence,
    stripAnsiAlloc,
    trimText,
} from "../../papergrid/src/index.cp";

/// Represents either a borrowed string slice or an owned heap-allocated string.
/// Mirrors `tabled::grid::records::into_records::EitherString`.
pub enum EitherStringTag {
    Borrowed,
    Owned,
}

pub const EitherString = union(EitherStringTag) {
    Borrowed: []const u8,
    Owned: []u8,

    /// Creates a borrowed `EitherString`.
    pub static fn borrowed(s: []const u8): EitherString {
        return EitherString { .Borrowed = s };
    }

    /// Creates an owned `EitherString` taking ownership of `buf`.
    pub static fn owned(buf: []u8): EitherString {
        return EitherString { .Owned = buf };
    }

    /// Duplicates `s` into an owned `EitherString`.
    pub static fn dupe(alloc: std.mem.Allocator, s: []const u8): !EitherString {
        const copy = try unsafe { alloc.dupe(u8, s) };
        return EitherString { .Owned = copy };
    }

    /// Creates an empty borrowed `EitherString`.
    pub static fn empty(): EitherString {
        return EitherString { .Borrowed = "" };
    }

    /// Returns the underlying slice.
    pub fn asStr(): []const u8 {
        switch (_) {
            .Borrowed => |s| return s,
            .Owned => |s| return s,
        }
    }

    /// Returns `true` if the string is empty.
    pub fn isEmpty(): bool {
        return _.asStr().len == 0;
    }

    /// Returns byte length.
    pub fn len(): usize {
        return _.asStr().len;
    }

    /// Returns `true` if this instance owns heap memory.
    pub fn isOwned(): bool {
        switch (_) {
            .Owned => return true,
            .Borrowed => return false,
        }
    }

    /// Clones into a new `EitherString` (duplicating if owned).
    pub fn clone(alloc: std.mem.Allocator): !EitherString {
        switch (_) {
            .Borrowed => |s| return EitherString { .Borrowed = s },
            .Owned => |s| return try EitherString.dupe(alloc, s),
        }
    }

    /// Converts into an owned slice, allocating if currently borrowed.
    pub fn intoOwned(alloc: std.mem.Allocator): ![]u8 {
        switch (_) {
            .Borrowed => |s| return try unsafe { alloc.dupe(u8, s) },
            .Owned => |s| return s,
        }
    }

    /// Frees memory if owned.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        switch (_.*) {
            .Owned => |s| {
                unsafe { alloc.free(s); }
                _.* = EitherString { .Borrowed = "" };
            },
            .Borrowed => {},
        }
    }

    /// Equality comparison against another `EitherString`.
    pub fn eql(other: EitherString): bool {
        return std.mem.eql(u8, _.asStr(), other.asStr());
    }

    /// Equality comparison against a raw slice.
    pub fn eqlStr(other: []const u8): bool {
        return std.mem.eql(u8, _.asStr(), other);
    }
};

/// A buffered UTF-8 writer that validates or collects UTF-8 bytes into an `OwnedBytes` buffer.
/// Mirrors `tabled::util::utf8_writer::UTF8Writer`.
pub struct UTF8Writer {
    pub buf: OwnedBytes? = null,

    /// Creates an empty `UTF8Writer`.
    pub static fn init(): UTF8Writer {
        return UTF8Writer {};
    }

    fn ensureBuf(*_, alloc: std.mem.Allocator): *OwnedBytes {
        if (_.buf == null) {
            _.buf = OwnedBytes.init(alloc);
        }
        return &_.buf.?;
    }

    /// Creates a `UTF8Writer` with pre-allocated capacity.
    pub static fn initCapacity(alloc: std.mem.Allocator, cap: usize): !UTF8Writer {
        let w = UTF8Writer {};
        try w.ensureBuf(alloc).reserve(cap);
        return w;
    }

    /// Releases buffer memory.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        if (_.buf != null) {
            _.buf.?.deinit();
            _.buf = null;
        }
    }

    /// Appends a UTF-8 byte slice.
    pub fn writeStr(*_, alloc: std.mem.Allocator, s: []const u8): !void {
        try _.ensureBuf(alloc).appendSlice(s);
    }

    /// Appends a single ASCII byte.
    pub fn writeByte(*_, alloc: std.mem.Allocator, b: u8): !void {
        try _.ensureBuf(alloc).appendByte(b);
    }

    /// Appends a single Unicode codepoint encoded as UTF-8.
    pub fn writeCodepoint(*_, alloc: std.mem.Allocator, cp: u21): !void {
        try writeCharBuf(_.ensureBuf(alloc), cp);
    }

    /// Appends `count` copies of Unicode codepoint `cp`.
    pub fn writeRepeat(*_, alloc: std.mem.Allocator, cp: u21, count: usize): !void {
        try repeatCharBuf(_.ensureBuf(alloc), cp, count);
    }

    /// Appends a newline byte `\n`.
    pub fn writeNewline(*_, alloc: std.mem.Allocator): !void {
        try _.ensureBuf(alloc).appendByte('\n');
    }

    /// Appends an unsigned integer formatted in base 10.
    pub fn writeUsize(*_, alloc: std.mem.Allocator, value: usize): !void {
        let tmp: [32]u8 = undefined;
        const formatted = std.fmt.bufPrint(&tmp, "{d}", .{ value }) catch "";
        try _.ensureBuf(alloc).appendSlice(formatted);
    }

    /// Returns the written bytes as a borrowed slice.
    pub fn asSlice(): []const u8 {
        if (b := _.buf) return b.asSlice();
        return "";
    }

    /// Returns the number of bytes written.
    pub fn len(): usize {
        if (b := _.buf) return b.items.len;
        return 0;
    }

    /// Clears the buffer while retaining allocated capacity.
    pub fn clear(*_) {
        if (_.buf != null) {
            _.buf.?.clearRetainingCapacity();
        }
    }

    /// Transfers ownership of the written bytes as a freshly owned slice.
    pub fn toOwnedSlice(*_, alloc: std.mem.Allocator): ![]u8 {
        if (_.buf == null) {
            return try unsafe { alloc.dupe(u8, "") };
        }
        return try _.buf.?.toOwnedSlice();
    }
}

fn writeCharBuf(out: *OwnedBytes, c: u21): !void {
    let buf: [4]u8 = undefined;
    const n = std.unicode.utf8Encode(c, &buf) catch {
        try out.appendByte('?');
        return;
    };
    try out.appendSlice(buf[0..n]);
}

fn repeatCharBuf(out: *OwnedBytes, c: u21, n: usize): !void {
    let i: usize = 0;
    while (i < n) {
        defer i += 1;
        try writeCharBuf(out, c);
    }
}

/// Result of splitting a string at a display-width boundary.
pub struct SplitWidthResult {
    pub left: []const u8,
    pub right: []const u8,
    pub left_width: usize,
}

/// Decodes a single UTF-8 codepoint starting at `text[idx]` and returns `(cp, byte_len)`.
pub struct DecodedChar {
    pub cp: u21,
    pub len: usize,
}

/// Decodes the UTF-8 scalar value at `text[idx]`. Falls back to 1-byte replacement on invalid UTF-8.
pub fn decodeUtf8At(text: []const u8, idx: usize): DecodedChar {
    if (idx >= text.len) {
        return DecodedChar { .cp = 0, .len = 0 };
    }
    const seq_len = std.unicode.utf8ByteSequenceLength(text[idx]) catch {
        return DecodedChar { .cp = text[idx], .len = 1 };
    };
    const clen: usize = @intCast(seq_len);
    if (idx + clen > text.len) {
        return DecodedChar { .cp = text[idx], .len = 1 };
    }
    const cp = std.unicode.utf8Decode(text[idx..idx + clen]) catch {
        return DecodedChar { .cp = text[idx], .len = 1 };
    };
    return DecodedChar { .cp = cp, .len = clen };
}

/// Counts the number of Unicode scalar values in `text` (excluding ANSI escape sequences if `ignore_ansi`).
pub fn countChars(text: []const u8, ignore_ansi: bool): usize {
    let count: usize = 0;
    let i: usize = 0;
    while (i < text.len) {
        if (ignore_ansi && text[i] == 0x1b) {
            const seq = scanAnsiSequence(text, i);
            if (seq > 0) {
                i += seq;
                continue;
            }
        }
        const decoded = decodeUtf8At(text, i);
        if (decoded.len == 0) break;
        i += decoded.len;
        count += 1;
    }
    return count;
}

/// Splits a single line `text` at display width `max_width`, preserving ANSI escape sequences
/// without counting them toward width.
/// Mirrors `tabled::util::string::split_at_pos` / `cut_str`.
pub fn splitAtWidth(text: []const u8, max_width: usize): SplitWidthResult {
    let i: usize = 0;
    let width: usize = 0;
    while (i < text.len) {
        if (text[i] == 0x1b) {
            const seq = scanAnsiSequence(text, i);
            if (seq > 0) {
                i += seq;
                continue;
            }
        }
        const decoded = decodeUtf8At(text, i);
        if (decoded.len == 0) break;
        const cw = getCharWidth(decoded.cp);
        if (width + cw > max_width) {
            break;
        }
        width += cw;
        i += decoded.len;
    }
    return SplitWidthResult {
        .left = text[0..i],
        .right = text[i..],
        .left_width = width,
    };
}

/// Returns the prefix of `text` whose display width is at most `max_width`.
/// If `text` contains ANSI sequences, appends `\x1b[0m` if an escape was left open.
pub fn cutStr(alloc: std.mem.Allocator, text: []const u8, max_width: usize): ![]u8 {
    if (!containsAnsi(text)) {
        const sp = splitAtWidth(text, max_width);
        return try unsafe { alloc.dupe(u8, sp.left) };
    }

    let out = OwnedBytes.init(alloc);

    let i: usize = 0;
    let width: usize = 0;
    let ansi_open = false;

    while (i < text.len) {
        if (text[i] == 0x1b) {
            const seq = scanAnsiSequence(text, i);
            if (seq > 0) {
                const slice = text[i..i + seq];
                try out.appendSlice(slice);
                if (std.mem.eql(u8, slice, ANSI_RESET)) {
                    ansi_open = false;
                } else {
                    ansi_open = true;
                }
                i += seq;
                continue;
            }
        }
        const decoded = decodeUtf8At(text, i);
        if (decoded.len == 0) break;
        const cw = getCharWidth(decoded.cp);
        if (width + cw > max_width) {
            break;
        }
        try out.appendSlice(text[i..i + decoded.len]);
        width += cw;
        i += decoded.len;
    }

    if (ansi_open) {
        try out.appendSlice(ANSI_RESET);
    }

    return try out.toOwnedSlice();
}

/// Returns the prefix of `text` up to `max_width` display columns, followed by `suffix`
/// (with optional `suffix_color`) when truncation occurred.
pub fn truncateLine(
    alloc: std.mem.Allocator,
    line: []const u8,
    max_width: usize,
    suffix: []const u8,
    suffix_color: ANSIStr?,
): ![]u8 {
    const lw = getLineWidth(line);
    if (lw <= max_width) {
        return try unsafe { alloc.dupe(u8, line) };
    }

    const sw = getLineWidth(suffix);
    if (max_width <= sw) {
        let out = OwnedBytes.init(alloc);
        const cut_suf = try cutStr(alloc, suffix, max_width);
        defer { unsafe { alloc.free(cut_suf); } }
        if (sc := suffix_color) {
            try out.appendSlice(sc.prefix);
            try out.appendSlice(cut_suf);
            try out.appendSlice(sc.suffix);
        } else {
            try out.appendSlice(cut_suf);
        }
        return try out.toOwnedSlice();
    }

    const keep_w = max_width - sw;
    const prefix = try cutStr(alloc, line, keep_w);
    defer { unsafe { alloc.free(prefix); } }

    let out = OwnedBytes.init(alloc);
    try out.appendSlice(prefix);
    if (suffix.len > 0) {
        if (sc := suffix_color) {
            try out.appendSlice(sc.prefix);
            try out.appendSlice(suffix);
            try out.appendSlice(sc.suffix);
        } else {
            try out.appendSlice(suffix);
        }
    }
    return try out.toOwnedSlice();
}

/// Truncates every line in multi-line `text` to `max_width` display columns.
pub fn truncateMultiline(
    alloc: std.mem.Allocator,
    text: []const u8,
    max_width: usize,
    suffix: []const u8,
    suffix_color: ANSIStr?,
): ![]u8 {
    let out = OwnedBytes.init(alloc);

    let it = getLines(text);
    let first = true;
    while (ln := it.next()) {
        if (!first) {
            try out.appendByte('\n');
        }
        first = false;
        const truncated = try truncateLine(alloc, ln, max_width, suffix, suffix_color);
        defer { unsafe { alloc.free(truncated); } }
        try out.appendSlice(truncated);
    }

    return try out.toOwnedSlice();
}

/// Splits a string into chunks of at most `max_width` display columns (hard character wrap),
/// preserving ANSI sequences across wrapped lines.
pub fn wrapLineHard(alloc: std.mem.Allocator, line: []const u8, max_width: usize): ![]u8 {
    if (max_width == 0) {
        return try unsafe { alloc.dupe(u8, "") };
    }
    if (getLineWidth(line) <= max_width) {
        return try unsafe { alloc.dupe(u8, line) };
    }

    let out = OwnedBytes.init(alloc);

    let active_ansi = OwnedBytes.init(alloc);

    let i: usize = 0;
    let cur_w: usize = 0;
    let need_prefix = false;

    while (i < line.len) {
        if (line[i] == 0x1b) {
            const seq = scanAnsiSequence(line, i);
            if (seq > 0) {
                const esc = line[i..i + seq];
                if (std.mem.eql(u8, esc, ANSI_RESET)) {
                    active_ansi.clearRetainingCapacity();
                } else {
                    try active_ansi.appendSlice(esc);
                }
                try out.appendSlice(esc);
                i += seq;
                continue;
            }
        }
        const decoded = decodeUtf8At(line, i);
        if (decoded.len == 0) break;
        const cw = getCharWidth(decoded.cp);

        if (cur_w > 0 && cur_w + cw > max_width) {
            if (active_ansi.items.len > 0) {
                try out.appendSlice(ANSI_RESET);
            }
            try out.appendByte('\n');
            cur_w = 0;
            need_prefix = active_ansi.items.len > 0;
        }

        if (need_prefix) {
            try out.appendSlice(active_ansi.items);
            need_prefix = false;
        }

        try out.appendSlice(line[i..i + decoded.len]);
        cur_w += cw;
        i += decoded.len;
    }

    return try out.toOwnedSlice();
}

/// Wraps a single line at word boundaries (`' '`, `'\t'`) up to `max_width` display columns.
/// Words wider than `max_width` are hard-wrapped onto subsequent lines.
pub fn wrapLineKeepWords(alloc: std.mem.Allocator, line: []const u8, max_width: usize): ![]u8 {
    if (max_width == 0) {
        return try unsafe { alloc.dupe(u8, "") };
    }
    if (getLineWidth(line) <= max_width) {
        return try unsafe { alloc.dupe(u8, line) };
    }

    let out = OwnedBytes.init(alloc);

    let cur_w: usize = 0;
    let i: usize = 0;
    let first_word_on_line = true;

    while (i < line.len) {
        // Skip leading spaces when starting a new wrapped line
        while (i < line.len && line[i] == ' ') {
            if (!first_word_on_line) {
                // Keep single space separator lazily when next word fits
                break;
            }
            i += 1;
        }
        if (i >= line.len) break;

        let had_space = false;
        while (i < line.len && line[i] == ' ') {
            had_space = true;
            i += 1;
        }
        if (i >= line.len) break;

        // Scan next word
        const word_start = i;
        while (i < line.len && line[i] != ' ') {
            if (line[i] == 0x1b) {
                const seq = scanAnsiSequence(line, i);
                if (seq > 0) {
                    i += seq;
                    continue;
                }
            }
            const decoded = decodeUtf8At(line, i);
            if (decoded.len == 0) break;
            i += decoded.len;
        }
        const word = line[word_start..i];
        const word_w = getLineWidth(word);

        if (first_word_on_line) {
            if (word_w <= max_width) {
                try out.appendSlice(word);
                cur_w = word_w;
                first_word_on_line = false;
            } else {
                const hard = try wrapLineHard(alloc, word, max_width);
                defer { unsafe { alloc.free(hard); } }
                try out.appendSlice(hard);
                // Find width of last line of `hard`
                let last_w: usize = 0;
                let lit = getLines(hard);
                while (hln := lit.next()) {
                    last_w = getLineWidth(hln);
                }
                cur_w = last_w;
                first_word_on_line = false;
            }
        } else {
            const sep_w: usize = if (had_space) 1 else 0;
            if (cur_w + sep_w + word_w <= max_width) {
                if (had_space) {
                    try out.appendByte(' ');
                }
                try out.appendSlice(word);
                cur_w += sep_w + word_w;
            } else {
                try out.appendByte('\n');
                if (word_w <= max_width) {
                    try out.appendSlice(word);
                    cur_w = word_w;
                } else {
                    const hard = try wrapLineHard(alloc, word, max_width);
                    defer { unsafe { alloc.free(hard); } }
                    try out.appendSlice(hard);
                    let last_w: usize = 0;
                    let lit = getLines(hard);
                    while (hln := lit.next()) {
                        last_w = getLineWidth(hln);
                    }
                    cur_w = last_w;
                }
            }
        }
    }

    return try out.toOwnedSlice();
}

/// Wraps every line of multi-line `text` to `max_width` display columns.
pub fn wrapText(alloc: std.mem.Allocator, text: []const u8, max_width: usize, keep_words: bool): ![]u8 {
    let out = OwnedBytes.init(alloc);

    let it = getLines(text);
    let first = true;
    while (ln := it.next()) {
        if (!first) {
            try out.appendByte('\n');
        }
        first = false;
        const wrapped = if (keep_words)
            try wrapLineKeepWords(alloc, ln, max_width)
        else
            try wrapLineHard(alloc, ln, max_width);
        defer { unsafe { alloc.free(wrapped); } }
        try out.appendSlice(wrapped);
    }

    return try out.toOwnedSlice();
}

/// Escapes control characters (`\n`, `\r`, `\t`, `\\`, `\"`) in `text` for debug/extended display.
/// Mirrors Rust's `str::escape_debug` used by `ExtendedTable`.
pub fn escapeDebug(alloc: std.mem.Allocator, text: []const u8): ![]u8 {
    let out = OwnedBytes.init(alloc);

    let i: usize = 0;
    while (i < text.len) {
        const b = text[i];
        if (b == '\n') {
            try out.appendSlice("\\n");
            i += 1;
        } else if (b == '\r') {
            try out.appendSlice("\\r");
            i += 1;
        } else if (b == '\t') {
            try out.appendSlice("\\t");
            i += 1;
        } else if (b == '\\') {
            try out.appendSlice("\\\\");
            i += 1;
        } else if (b == '"') {
            try out.appendSlice("\\\"");
            i += 1;
        } else if (b < 0x20 || b == 0x7f) {
            let tmp: [8]u8 = undefined;
            const esc = std.fmt.bufPrint(&tmp, "\\u{{{x}}}", .{ b }) catch "";
            try out.appendSlice(esc);
            i += 1;
        } else {
            const decoded = decodeUtf8At(text, i);
            if (decoded.len == 0) break;
            try out.appendSlice(text[i..i + decoded.len]);
            i += decoded.len;
        }
    }

    return try out.toOwnedSlice();
}

/// Strips `\r` characters and optionally replaces tabs or cleans non-printable ASCII control bytes.
pub fn cleanCharset(alloc: std.mem.Allocator, text: []const u8): ![]u8 {
    let out = OwnedBytes.init(alloc);

    let i: usize = 0;
    while (i < text.len) {
        const b = text[i];
        if (b == '\r') {
            i += 1;
            continue;
        }
        if (b == '\n' || b == '\t' || b >= 0x20) {
            try out.appendByte(b);
        }
        i += 1;
    }

    return try out.toOwnedSlice();
}

/// Limits a multi-line string to at most `max_lines` lines.
pub fn limitLines(alloc: std.mem.Allocator, text: []const u8, max_lines: usize): ![]u8 {
    if (max_lines == 0) {
        return try unsafe { alloc.dupe(u8, "") };
    }
    const n = countLines(text);
    if (n <= max_lines) {
        return try unsafe { alloc.dupe(u8, text) };
    }

    let out = OwnedBytes.init(alloc);

    let it = getLines(text);
    let idx: usize = 0;
    while (ln := it.next()) {
        if (idx >= max_lines) break;
        if (idx > 0) {
            try out.appendByte('\n');
        }
        try out.appendSlice(ln);
        idx += 1;
    }

    return try out.toOwnedSlice();
}

/// Increases the number of lines in `text` to at least `min_lines` by appending empty lines.
pub fn increaseLines(alloc: std.mem.Allocator, text: []const u8, min_lines: usize): ![]u8 {
    const n = countLines(text);
    if (n >= min_lines) {
        return try unsafe { alloc.dupe(u8, text) };
    }

    const extra = min_lines - n;
    let out = OwnedBytes.init(alloc);
    try out.appendSlice(text);

    let i: usize = 0;
    while (i < extra) {
        defer i += 1;
        try out.appendByte('\n');
    }

    return try out.toOwnedSlice();
}

/// Converts ASCII letters in `text` to uppercase, preserving ANSI escape sequences.
pub fn toUpperAscii(alloc: std.mem.Allocator, text: []const u8): ![]u8 {
    let out = try unsafe { alloc.dupe(u8, text) };
    let i: usize = 0;
    while (i < out.len) {
        if (out[i] == 0x1b) {
            const seq = scanAnsiSequence(out, i);
            if (seq > 0) {
                i += seq;
                continue;
            }
        }
        if (out[i] >= 'a' && out[i] <= 'z') {
            out[i] = out[i] - 32;
        }
        i += 1;
    }
    return out;
}

/// Converts ASCII letters in `text` to lowercase, preserving ANSI escape sequences.
pub fn toLowerAscii(alloc: std.mem.Allocator, text: []const u8): ![]u8 {
    let out = try unsafe { alloc.dupe(u8, text) };
    let i: usize = 0;
    while (i < out.len) {
        if (out[i] == 0x1b) {
            const seq = scanAnsiSequence(out, i);
            if (seq > 0) {
                i += seq;
                continue;
            }
        }
        if (out[i] >= 'A' && out[i] <= 'Z') {
            out[i] = out[i] + 32;
        }
        i += 1;
    }
    return out;
}

/// Pads `text` on the right with `fill` up to `target_width` display columns.
pub fn padRightWidth(alloc: std.mem.Allocator, text: []const u8, target_width: usize, fill: u21): ![]u8 {
    const w = getLineWidth(text);
    let out = OwnedBytes.init(alloc);
    try out.appendSlice(text);
    if (target_width > w) {
        try repeatCharBuf(&out, fill, target_width - w);
    }
    return try out.toOwnedSlice();
}

/// Pads `text` on the left with `fill` up to `target_width` display columns.
pub fn padLeftWidth(alloc: std.mem.Allocator, text: []const u8, target_width: usize, fill: u21): ![]u8 {
    const w = getLineWidth(text);
    let out = OwnedBytes.init(alloc);
    if (target_width > w) {
        try repeatCharBuf(&out, fill, target_width - w);
    }
    try out.appendSlice(text);
    return try out.toOwnedSlice();
}

/// Centers `text` within `target_width` display columns using `fill`.
pub fn padCenterWidth(alloc: std.mem.Allocator, text: []const u8, target_width: usize, fill: u21): ![]u8 {
    const w = getLineWidth(text);
    if (w >= target_width) {
        return try unsafe { alloc.dupe(u8, text) };
    }
    const diff = target_width - w;
    const left_pad = diff / 2;
    const right_pad = diff - left_pad;
    let out = OwnedBytes.init(alloc);
    try repeatCharBuf(&out, fill, left_pad);
    try out.appendSlice(text);
    try repeatCharBuf(&out, fill, right_pad);
    return try out.toOwnedSlice();
}

/// Formats an integer into an owned decimal string.
pub fn formatUsize(alloc: std.mem.Allocator, val: usize): ![]u8 {
    return try std.fmt.allocPrint(alloc, "{d}", .{ val });
}

/// Formats a signed integer into an owned decimal string.
pub fn formatI64(alloc: std.mem.Allocator, val: i64): ![]u8 {
    return try std.fmt.allocPrint(alloc, "{d}", .{ val });
}

/// Formats a floating-point number into an owned string.
pub fn formatF64(alloc: std.mem.Allocator, val: f64): ![]u8 {
    return try std.fmt.allocPrint(alloc, "{d}", .{ val });
}

/// An iterator that visits every `(row, col)` cell of a 2D grid in row-major order.
/// Mirrors `tabled::iter::LayoutIterator`.
pub struct LayoutIterator {
    pub count_rows: usize,
    pub count_cols: usize,
    pub row: usize = 0,
    pub col: usize = 0,

    pub static fn init(count_rows: usize, count_cols: usize): LayoutIterator {
        return LayoutIterator {
            .count_rows = count_rows,
            .count_cols = count_cols,
        };
    }

    /// Returns the next `(row, col)` pair, or `null` when exhausted.
    pub fn next(*_): struct { row: usize, col: usize }? {
        if (_.count_rows == 0 || _.count_cols == 0) {
            return null;
        }
        if (_.row >= _.count_rows) {
            return null;
        }
        const r = _.row;
        const c = _.col;
        _.col += 1;
        if (_.col >= _.count_cols) {
            _.col = 0;
            _.row += 1;
        }
        return .{ .row = r, .col = c };
    }

    /// Resets the iterator to `(0, 0)`.
    pub fn reset(*_) {
        _.row = 0;
        _.col = 0;
    }

    /// Returns the total number of cells remaining.
    pub fn remaining(): usize {
        if (_.row >= _.count_rows || _.count_cols == 0) {
            return 0;
        }
        const total = _.count_rows * _.count_cols;
        const visited = _.row * _.count_cols + _.col;
        if (visited >= total) return 0;
        return total - visited;
    }
}

/// An iterator that visits every `(row, col)` cell in column-major order.
pub struct ColumnMajorIterator {
    pub count_rows: usize,
    pub count_cols: usize,
    pub row: usize = 0,
    pub col: usize = 0,

    pub static fn init(count_rows: usize, count_cols: usize): ColumnMajorIterator {
        return ColumnMajorIterator {
            .count_rows = count_rows,
            .count_cols = count_cols,
        };
    }

    pub fn next(*_): struct { row: usize, col: usize }? {
        if (_.count_rows == 0 || _.count_cols == 0) {
            return null;
        }
        if (_.col >= _.count_cols) {
            return null;
        }
        const r = _.row;
        const c = _.col;
        _.row += 1;
        if (_.row >= _.count_rows) {
            _.row = 0;
            _.col += 1;
        }
        return .{ .row = r, .col = c };
    }

    pub fn reset(*_) {
        _.row = 0;
        _.col = 0;
    }
}

/// Computes the sum of a slice of `usize` values.
pub fn sumUsize(values: []const usize): usize {
    let total: usize = 0;
    for (v of values) {
        total += v;
    }
    return total;
}

/// Returns the maximum value in a slice of `usize`, or 0 if empty.
pub fn maxUsize(values: []const usize): usize {
    let m: usize = 0;
    for (v of values) {
        if (v > m) m = v;
    }
    return m;
}

/// Copies a struct by value whether `val` is passed by value (`T`) or by pointer (`*const T`).
pub fn copyStruct(comptime T: type, val: anytype): T {
    if (comptime @typeInfo(@TypeOf(val)) == .pointer) {
        return val.*;
    }
    return val;
}

/// Returns the minimum value in a slice of `usize`, or 0 if empty.
pub fn minUsize(values: []const usize): usize {
    if (values.len == 0) return 0;
    let m: usize = values[0];
    for (v of values[1..]) {
        if (v < m) m = v;
    }
    return m;
}
