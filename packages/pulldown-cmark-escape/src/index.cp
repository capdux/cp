// Source: crates.io/pulldown-cmark-escape@0.11.0 (https://github.com/raphlinus/pulldown-cmark, MIT) | Upstream LOC: 405 -> CP LOC: 354 (87.4%)
//
// Copyright 2015 Google Inc. All rights reserved.
// Utility functions for HTML escaping. Only useful when building your own HTML renderer.
// Ported 1:1 from crates.io/pulldown-cmark-escape@0.11.0.

const std = @import("std");

/// Lookup table of ASCII bytes that are safe unescaped inside an `href` attribute.
pub const HREF_SAFE: [128]u8 = [
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 1, 0, 1, 1, 1, 0, 0, 1, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 1, 0, 1,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 0, 0, 1, 1,
    0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 0, 0, 1, 0,
];

/// Uppercase hexadecimal digits used for percent-encoding in `escapeHref`.
pub const HEX_CHARS: []const u8 = "0123456789ABCDEF";
/// HTML entity for `&`.
pub const AMP_ESCAPE: []const u8 = "&amp;";
/// Hex HTML entity for `'` used inside `href`.
pub const SINGLE_QUOTE_ESCAPE: []const u8 = "&#x27;";

/// Builds a 256-entry escape lookup table for HTML attribute or body text escaping.
pub fn createHtmlEscapeTable(body: bool): [256]u8 {
    let table: [256]u8 = [0; 256];
    table['&'] = 1;
    table['<'] = 2;
    table['>'] = 3;
    if (!body) {
        table['"'] = 4;
        table['\''] = 5;
    }
    return table;
}

/// Escape lookup table for HTML attributes (`&`, `<`, `>`, `"`, `'`).
pub const HTML_ESCAPE_TABLE: [256]u8 = createHtmlEscapeTable(false);

/// Escape lookup table for HTML body text (`&`, `<`, `>`).
pub const HTML_BODY_TEXT_ESCAPE_TABLE: [256]u8 = createHtmlEscapeTable(true);

/// Replacement sequences indexed by values in `HTML_ESCAPE_TABLE`.
pub const HTML_ESCAPES: [6][]const u8 = [
    "",
    "&amp;",
    "&lt;",
    "&gt;",
    "&quot;",
    "&#39;",
];

/// Vector chunk width matching upstream 128-bit SIMD scanner (`VECTOR_SIZE = 16`).
pub const VECTOR_SIZE: usize = 16;

/// Trait-like string sink (`StrWrite` implementation for growable UTF-8 buffers).
pub struct StringWriter {
    alloc: std.mem.Allocator;
    buf: std.ArrayList(u8);

    /// Creates a new empty `StringWriter`.
    pub static fn init(alloc: std.mem.Allocator): StringWriter {
        return StringWriter {
            alloc: alloc,
            buf: std.ArrayList(u8).empty,
        };
    }

    /// Creates a new `StringWriter` with preallocated capacity.
    pub static fn initCapacity(alloc: std.mem.Allocator, cap: usize): StringWriter! {
        const list = try std.ArrayList(u8).initCapacity(alloc, cap);
        return StringWriter {
            alloc: alloc,
            buf: list,
        };
    }

    /// Releases the internal buffer.
    pub fn deinit(*_) {
        _.buf.deinit(_.alloc);
    }

    /// Appends a UTF-8 string slice (`StrWrite::write_str`).
    pub fn writeStr(*_, s: []const u8)! {
        if (s.len == 0) {
            return;
        }
        try _.buf.appendSlice(_.alloc, s);
    }

    /// Writes a formatted string (`StrWrite::write_fmt`).
    pub fn writeFmt(*_, @comptime fmt_str: []const u8, args: auto)! {
        const formatted = try std.fmt.allocPrint(_.alloc, fmt_str, args);
        defer { unsafe { _.alloc.free(formatted); } }
        try _.buf.appendSlice(_.alloc, formatted);
    }

    /// Returns the written bytes as a read-only slice.
    pub fn asStr(): []const u8 {
        return _.buf.items;
    }

    /// Clears the buffer while keeping allocated capacity.
    pub fn clear(*_) {
        _.buf.clearRetainingCapacity();
    }

    /// Transfers ownership of the accumulated slice to the caller.
    pub fn toOwnedSlice(*_): []u8! {
        return try _.buf.toOwnedSlice(_.alloc);
    }
}

/// Wrapper around an I/O byte writer (`std::io::Write` equivalent).
/// Mirrors upstream's `IoWriter<W>(pub W)` distinction between byte-oriented
/// I/O writers and string-oriented writers.
pub struct IoWriter<W> {
    inner: W;

    /// Wraps an underlying writer `w`.
    pub static fn new(w: W): IoWriter<W> {
        return IoWriter<W> { inner: w };
    }

    /// Writes all bytes of `s` to the underlying writer.
    pub fn writeStr(*_, s: []const u8)! {
        if (s.len == 0) {
            return;
        }
        try _.inner.writeAll(s);
    }

    /// Formats and writes to the underlying writer.
    pub fn writeFmt(*_, @comptime fmt_str: []const u8, args: auto)! {
        try _.inner.print(fmt_str, args);
    }
}

/// Wrapper around a formatting writer (`std::fmt::Write` equivalent).
/// Mirrors upstream's `FmtWriter<W>(pub W)`.
pub struct FmtWriter<W> {
    inner: W;

    /// Wraps an underlying formatting writer `w`.
    pub static fn new(w: W): FmtWriter<W> {
        return FmtWriter<W> { inner: w };
    }

    /// Writes string slice `s` to the underlying writer.
    pub fn writeStr(*_, s: []const u8)! {
        if (s.len == 0) {
            return;
        }
        try _.inner.writeStr(s);
    }

    /// Formats and writes to the underlying writer.
    pub fn writeFmt(*_, @comptime fmt_str: []const u8, args: auto)! {
        try _.inner.writeFmt(fmt_str, args);
    }
}

/// Writes an `href` to the writer `w`, escaping href-unsafe bytes.
///
/// - `&` is escaped as `&amp;`
/// - `'` is escaped as `&#x27;`
/// - All other bytes >= 0x80 or with `HREF_SAFE[c] == 0` are percent-encoded as `%XX`.
pub fn escapeHref(w: auto, s: []const u8)! {
    let mark: usize = 0;
    let i: usize = 0;
    while (i < s.len) {
        const c = s[i];
        if (c >= 0x80 || HREF_SAFE[@as(usize, c)] == 0) {
            if (mark < i) {
                try w.writeStr(s[mark..i]);
            }
            if (c == '&') {
                try w.writeStr(AMP_ESCAPE);
            } else if (c == '\'') {
                try w.writeStr(SINGLE_QUOTE_ESCAPE);
            } else {
                let buf: [3]u8 = ['%', 0, 0];
                buf[1] = HEX_CHARS[@as(usize, (c >> 4) & 0x0F)];
                buf[2] = HEX_CHARS[@as(usize, c & 0x0F)];
                try w.writeStr(buf[0..3]);
            }
            mark = i + 1;
        }
        i += 1;
    }
    try w.writeStr(s[mark..]);
}

/// Writes the given string to the `StrWrite` sink, replacing special HTML bytes
/// (`<`, `>`, `&`, `"`, `'`) by escape sequences.
///
/// Use this function to write output to quoted HTML attributes.
/// Since this function doesn't escape spaces, unquoted attributes cannot be used.
pub fn escapeHtml(w: auto, s: []const u8)! {
    if (s.len >= VECTOR_SIZE) {
        try escapeHtmlSimd(w, s, &HTML_ESCAPE_TABLE);
    } else {
        try escapeHtmlScalar(w, s, &HTML_ESCAPE_TABLE);
    }
}

/// For use in HTML body text, writes the given string to the `StrWrite` sink,
/// replacing special HTML bytes (`<`, `>`, `&`) by escape sequences.
///
/// This function should be used for escaping text nodes, not attributes.
/// If you aren't sure what the difference is, use `escapeHtml`.
pub fn escapeHtmlBodyText(w: auto, s: []const u8)! {
    if (s.len >= VECTOR_SIZE) {
        try escapeHtmlSimd(w, s, &HTML_BODY_TEXT_ESCAPE_TABLE);
    } else {
        try escapeHtmlScalar(w, s, &HTML_BODY_TEXT_ESCAPE_TABLE);
    }
}

/// Scalar HTML escape scanner using a 256-byte lookup table.
pub fn escapeHtmlScalar(w: auto, s: []const u8, table: *const [256]u8)! {
    let mark: usize = 0;
    let i: usize = 0;
    while (i < s.len) {
        let found = false;
        while (i < s.len) {
            if (table[@as(usize, s[i])] != 0) {
                found = true;
                break;
            }
            i += 1;
        }
        if (!found) {
            break;
        }
        const c = s[i];
        const escape_idx = table[@as(usize, c)];
        const escape_seq = HTML_ESCAPES[@as(usize, escape_idx)];
        try w.writeStr(s[mark..i]);
        try w.writeStr(escape_seq);
        i += 1;
        mark = i;
    }
    try w.writeStr(s[mark..]);
}

/// Creates the 16-byte lower-nibble lookup table matching upstream `simd::create_lookup`.
pub fn createSimdLookup(): [16]u8 {
    let table: [16]u8 = [0; 16];
    table['<' & 0x0F] = '<';
    table['>' & 0x0F] = '>';
    table['&' & 0x0F] = '&';
    table['"' & 0x0F] = '"';
    table['\'' & 0x0F] = '\'';
    table[0] = 0x7F;
    return table;
}

/// Computes a 16-bit mask at `offset` in `bytes` where bit `k` is 1 iff `bytes[offset + k]`
/// is one of `<`, `>`, `&`, `"`, or `'`.
/// Requires `bytes.len >= offset + VECTOR_SIZE`.
pub fn computeSpecialMask(bytes: []const u8, offset: usize): u16 {
    const lookup = createSimdLookup();
    let mask: u16 = 0;
    let k: usize = 0;
    while (k < VECTOR_SIZE) {
        const b = bytes[offset + k];
        const expected = if ((b & 0x80) != 0) lookup[0] else lookup[@as(usize, b & 0x0F)];
        if (expected == b) {
            mask |= (@as(u16, 1) << @as(u4, @intCast(k)));
        }
        k += 1;
    }
    return mask;
}

/// Vectorized/chunked HTML escape path mirroring upstream `simd::escape_html`.
/// Processes 16-byte blocks via `computeSpecialMask` and emits slices between matches.
pub fn escapeHtmlSimd(w: auto, s: []const u8, table: *const [256]u8)! {
    if (s.len < VECTOR_SIZE) {
        try escapeHtmlScalar(w, s, table);
        return;
    }
    let mark: usize = 0;
    let offset: usize = 0;
    const upperbound = s.len - VECTOR_SIZE;
    while (offset < upperbound) {
        let mask = computeSpecialMask(s, offset);
        while (mask != 0) {
            const ix = @as(usize, @ctz(mask));
            const pos = offset + ix;
            const entry = @as(usize, table[@as(usize, s[pos])]);
            try w.writeStr(s[mark..pos]);
            mark = pos + 1;
            if (entry == 0) {
                try w.writeStr(s[pos..mark]);
            } else {
                try w.writeStr(HTML_ESCAPES[entry]);
            }
            mask &= mask - 1;
        }
        offset += VECTOR_SIZE;
    }
    // Final aligned 16-byte chunk covering the tail of the slice.
    let tail_mask = computeSpecialMask(s, upperbound);
    const shift = offset - upperbound;
    if (shift < 16) {
        tail_mask >>= @as(u4, @intCast(shift));
    } else {
        tail_mask = 0;
    }
    while (tail_mask != 0) {
        const ix = @as(usize, @ctz(tail_mask));
        const pos = offset + ix;
        const entry = @as(usize, table[@as(usize, s[pos])]);
        try w.writeStr(s[mark..pos]);
        mark = pos + 1;
        if (entry == 0) {
            try w.writeStr(s[pos..mark]);
        } else {
            try w.writeStr(HTML_ESCAPES[entry]);
        }
        tail_mask &= tail_mask - 1;
    }
    try w.writeStr(s[mark..]);
}

/// Convenience helper: escapes an href into a newly allocated byte slice.
pub fn escapeHrefToString(alloc: std.mem.Allocator, s: []const u8): []u8! {
    let w = try StringWriter.initCapacity(alloc, s.len);
    errdefer w.deinit();
    try escapeHref(*w, s);
    return try w.toOwnedSlice();
}

/// Convenience helper: escapes HTML attribute text into a newly allocated byte slice.
pub fn escapeHtmlToString(alloc: std.mem.Allocator, s: []const u8): []u8! {
    let w = try StringWriter.initCapacity(alloc, s.len);
    errdefer w.deinit();
    try escapeHtml(*w, s);
    return try w.toOwnedSlice();
}

/// Convenience helper: escapes HTML body text into a newly allocated byte slice.
pub fn escapeHtmlBodyTextToString(alloc: std.mem.Allocator, s: []const u8): []u8! {
    let w = try StringWriter.initCapacity(alloc, s.len);
    errdefer w.deinit();
    try escapeHtmlBodyText(*w, s);
    return try w.toOwnedSlice();
}
