// Source: crates.io/pulldown-cmark (https://github.com/pulldown-cmark/pulldown-cmark)
// lib/md/escape.cp — HTML, attribute, body-text, and href escaping utilities (pulldown-cmark-escape)

import * as std from "std";
import { OwnedBytes } from "cap:col";

/// Feature flag enabling standard allocator-backed writer adapters (`pulldown-cmark-escape` `std`).
const FEATURE_ESCAPE_STD: bool = true;

/// Feature flag enabling XML-specific escaping helpers.
const FEATURE_ESCAPE_XML: bool = true;

/// Lookup table of ASCII bytes that are safe unescaped inside an `href` attribute.
///
/// Matches `pulldown_cmark_escape::HREF_SAFE` 1:1.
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

/// Uppercase hexadecimal digits used for percent-encoding unsafe `href` bytes.
pub const ESCAPE_HEX_CHARS: []const u8 = "0123456789ABCDEF";

/// Escaped entity sequence for `&`.
pub const AMP_ESCAPE: []const u8 = "&amp;";

/// Escaped entity sequence for `'` inside `href` attributes.
pub const SINGLE_QUOTE_ESCAPE: []const u8 = "&#x27;";

/// Escape sequences indexed by table entry (`0` = none, `1` = `&`, `2` = `<`,
/// `3` = `>`, `4` = `"`, `5` = `'`).
pub const HTML_ESCAPES: [6][]const u8 = [
    "",
    "&amp;",
    "&lt;",
    "&gt;",
    "&quot;",
    "&#39;",
];

/// Returns the HTML escape table index for byte `c` (`body = true` skips quotes).
pub fn htmlEscapeCode(c: u8, body: bool): u8 {
    if (c == '&') return 1;
    if (c == '<') return 2;
    if (c == '>') return 3;
    if (!body) {
        if (c == '"') return 4;
        if (c == '\'') return 5;
    }
    return 0;
}

/// Returns `true` if `s` contains any byte that requires HTML attribute escaping.
pub fn needsHtmlEscape(s: []const u8): bool {
    let i: usize = 0;
    while (i < s.len) {
        if (htmlEscapeCode(s[i], false) != 0) return true;
        i += 1;
    }
    return false;
}

/// Returns `true` if `s` contains any byte that requires HTML body-text escaping.
pub fn needsHtmlBodyEscape(s: []const u8): bool {
    let i: usize = 0;
    while (i < s.len) {
        if (htmlEscapeCode(s[i], true) != 0) return true;
        i += 1;
    }
    return false;
}

/// Returns `true` if `s` contains any byte that requires `href` percent/entity escaping.
pub fn needsHrefEscape(s: []const u8): bool {
    let i: usize = 0;
    while (i < s.len) {
        const c = s[i];
        if (c >= 0x80 || HREF_SAFE[c] == 0) return true;
        i += 1;
    }
    return false;
}

/// Error status returned by `StrWrite` implementations.
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum WriteStatus: u8 {
    /// Write succeeded.
    Ok = 0,
    /// Allocation failed (out of memory).
    OutOfMemory = 1,
    /// Fixed-capacity buffer ran out of space.
    BufferFull = 2,
    /// Underlying I/O error.
    IoError = 3,
}

/// Trait that allows writing UTF-8 string slices to an output sink.
///
/// Mirrors `pulldown_cmark_escape::StrWrite` so HTML renderers and escapers
/// can target growable buffers, I/O wrappers, formatters, or fixed slices.
pub trait StrWrite {
    /// Writes a UTF-8 string slice into the sink.
    fn writeStr(*_, s: []const u8): WriteStatus;

    /// Writes a single ASCII/UTF-8 byte into the sink.
    fn writeByte(*_, b: u8): WriteStatus;

    /// Writes an unsigned 64-bit integer formatted in base 10.
    fn writeU64(*_, value: u64): WriteStatus;
}

/// Growable UTF-8 string buffer implementing `StrWrite`.
///
/// Equivalent to `pulldown_cmark_escape::StrWrite for alloc::string::String`.
pub struct StringWriter {
    /// Backing byte storage.
    pub buf: OwnedBytes,
    /// Allocator used for buffer growth.
    pub allocator: std.mem.Allocator,

    /// Creates a new empty `StringWriter`.
    pub static fn init(allocator: std.mem.Allocator): StringWriter {
        return StringWriter{
            buf: OwnedBytes.init(allocator),
            allocator: allocator,
        };
    }

    /// Creates a `StringWriter` with pre-allocated capacity.
    pub static fn initCapacity(allocator: std.mem.Allocator, cap: usize): StringWriter {
        let sw = StringWriter{
            buf: OwnedBytes.init(allocator),
            allocator: allocator,
        };
        sw.buf.reserve(cap) catch {};
        return sw;
    }

    /// Releases all backing memory.
    pub fn deinit(*_) {
        _.buf.deinit();
    }

    /// Returns the written bytes as a slice.
    pub fn asStr(): []const u8 {
        return _.buf.items;
    }

    /// Returns the number of written bytes.
    pub fn len(): usize {
        return _.buf.items.len;
    }

    /// Returns `true` if no bytes have been written.
    pub fn isEmpty(): bool {
        return _.buf.items.len == 0;
    }

    /// Clears the buffer while retaining allocated capacity.
    pub fn clear(*_) {
        _.buf.clearRetainingCapacity();
    }

    /// Transfers ownership of the written slice to the caller.
    pub fn toOwnedSlice(*_): ([]u8)! {
        return _.buf.toOwnedSlice() catch return error.OutOfMemory;
    }
}

impl StrWrite for StringWriter {
    pub fn writeStr(*_, s: []const u8): WriteStatus {
        if (s.len == 0) return WriteStatus.Ok;
        _.buf.appendSlice(s) catch {
            return WriteStatus.OutOfMemory;
        };
        return WriteStatus.Ok;
    }

    pub fn writeByte(*_, b: u8): WriteStatus {
        _.buf.appendByte(b) catch {
            return WriteStatus.OutOfMemory;
        };
        return WriteStatus.Ok;
    }

    pub fn writeU64(*_, value: u64): WriteStatus {
        let tmp: [24]u8 = undefined;
        const formatted = formatU64ToSlice(value, &tmp);
        return _.writeStr(formatted);
    }
}

/// Wrapper around a growable byte sink matching `pulldown_cmark_escape::IoWriter`.
///
/// Tracks total bytes written and last error status.
@cfg(FEATURE_ESCAPE_STD)
pub struct IoWriter {
    /// Underlying byte sink.
    pub inner: StringWriter,
    /// Cumulative number of bytes written.
    pub bytes_written: usize = 0,
    /// Last non-Ok status encountered, if any.
    pub last_status: WriteStatus = WriteStatus.Ok,

    /// Creates a new `IoWriter` backed by `allocator`.
    pub static fn init(allocator: std.mem.Allocator): IoWriter {
        return IoWriter{
            inner: StringWriter.init(allocator),
            bytes_written: 0,
            last_status: WriteStatus.Ok,
        };
    }

    /// Releases underlying storage.
    pub fn deinit(*_) {
        _.inner.deinit();
    }

    /// Returns the accumulated output slice.
    pub fn asStr(): []const u8 {
        return _.inner.asStr();
    }

    /// Returns `true` if no write error has occurred.
    pub fn isOk(): bool {
        return _.last_status == WriteStatus.Ok;
    }
}

impl StrWrite for IoWriter {
    pub fn writeStr(*_, s: []const u8): WriteStatus {
        const st = _.inner.writeStr(s);
        if (st == WriteStatus.Ok) {
            _.bytes_written += s.len;
        } else {
            _.last_status = st;
        }
        return st;
    }

    pub fn writeByte(*_, b: u8): WriteStatus {
        const st = _.inner.writeByte(b);
        if (st == WriteStatus.Ok) {
            _.bytes_written += 1;
        } else {
            _.last_status = st;
        }
        return st;
    }

    pub fn writeU64(*_, value: u64): WriteStatus {
        let tmp: [24]u8 = undefined;
        const formatted = formatU64ToSlice(value, &tmp);
        return _.writeStr(formatted);
    }
}

/// Formatting writer adapter matching `pulldown_cmark_escape::FmtWriter`.
pub struct FmtWriter {
    /// Underlying string buffer.
    pub inner: StringWriter,
    /// Number of write calls performed.
    pub write_calls: usize = 0,

    /// Creates a new `FmtWriter` backed by `allocator`.
    pub static fn init(allocator: std.mem.Allocator): FmtWriter {
        return FmtWriter{
            inner: StringWriter.init(allocator),
            write_calls: 0,
        };
    }

    /// Releases underlying storage.
    pub fn deinit(*_) {
        _.inner.deinit();
    }

    /// Returns the formatted string slice.
    pub fn asStr(): []const u8 {
        return _.inner.asStr();
    }
}

impl StrWrite for FmtWriter {
    pub fn writeStr(*_, s: []const u8): WriteStatus {
        _.write_calls += 1;
        return _.inner.writeStr(s);
    }

    pub fn writeByte(*_, b: u8): WriteStatus {
        _.write_calls += 1;
        return _.inner.writeByte(b);
    }

    pub fn writeU64(*_, value: u64): WriteStatus {
        _.write_calls += 1;
        return _.inner.writeU64(value);
    }
}

/// Allocation-free writer targeting a caller-owned fixed byte slice.
@[derive(Debug)]
pub struct SliceWriter {
    /// Target byte buffer.
    pub buf: []u8,
    /// Current write cursor within `buf`.
    pub pos: usize = 0,
    /// Set to `true` if a write exceeded `buf.len`.
    pub overflow: bool = false,

    /// Creates a `SliceWriter` over `buf`.
    pub static fn init(buf: []u8): SliceWriter {
        return SliceWriter{
            buf: buf,
            pos: 0,
            overflow: false,
        };
    }

    /// Returns the written prefix of `buf`.
    pub fn asStr(): []const u8 {
        return _.buf[0.._.pos];
    }

    /// Returns remaining writable capacity in bytes.
    pub fn remaining(): usize {
        return _.buf.len - _.pos;
    }

    /// Resets cursor to 0.
    pub fn reset(*_) {
        _.pos = 0;
        _.overflow = false;
    }
}

impl StrWrite for SliceWriter {
    pub fn writeStr(*_, s: []const u8): WriteStatus {
        if (_.pos + s.len > _.buf.len) {
            _.overflow = true;
            return WriteStatus.BufferFull;
        }
        let i: usize = 0;
        while (i < s.len) {
            _.buf[_.pos + i] = s[i];
            i += 1;
        }
        _.pos += s.len;
        return WriteStatus.Ok;
    }

    pub fn writeByte(*_, b: u8): WriteStatus {
        if (_.pos >= _.buf.len) {
            _.overflow = true;
            return WriteStatus.BufferFull;
        }
        _.buf[_.pos] = b;
        _.pos += 1;
        return WriteStatus.Ok;
    }

    pub fn writeU64(*_, value: u64): WriteStatus {
        let tmp: [24]u8 = undefined;
        const formatted = formatU64ToSlice(value, &tmp);
        return _.writeStr(formatted);
    }
}

/// Formats `value` as decimal ASCII digits into `buf` and returns the populated slice.
pub fn formatU64ToSlice(value: u64, buf: *[24]u8): []const u8 {
    if (value == 0) {
        buf.*[0] = '0';
        return buf.*[0..1];
    }
    let n = value;
    let idx: usize = 24;
    while (n > 0) {
        idx -= 1;
        buf.*[idx] = ('0' + (n % 10)) as u8;
        n /= 10;
    }
    return buf.*[idx..24];
}

/// Writes an `href` value to `w`, escaping `href`-unsafe bytes.
///
/// `&` is escaped as `&amp;`, `'` as `&#x27;`, and any other byte outside
/// `HREF_SAFE` (including non-ASCII bytes) is percent-encoded as `%XX`.
pub fn escapeHref(w: *StringWriter, s: []const u8): WriteStatus {
    let mark: usize = 0;
    let i: usize = 0;
    while (i < s.len) {
        const c = s[i];
        if (c >= 0x80 || HREF_SAFE[c] == 0) {
            if (mark < i) {
                const st = w.writeStr(s[mark..i]);
                if (st != WriteStatus.Ok) return st;
            }
            if (c == '&') {
                const st = w.writeStr(AMP_ESCAPE);
                if (st != WriteStatus.Ok) return st;
            } else if (c == '\'') {
                const st = w.writeStr(SINGLE_QUOTE_ESCAPE);
                if (st != WriteStatus.Ok) return st;
            } else {
                let pct: [3]u8 = [
                    '%',
                    ESCAPE_HEX_CHARS[(c >> 4) & 0x0F],
                    ESCAPE_HEX_CHARS[c & 0x0F],
                ];
                const st = w.writeStr(pct[0..3]);
                if (st != WriteStatus.Ok) return st;
            }
            mark = i + 1;
        }
        i += 1;
    }
    if (mark < s.len) {
        return w.writeStr(s[mark..]);
    }
    return WriteStatus.Ok;
}

/// Internal scalar HTML escaper shared by `escapeHtml` and `escapeHtmlBodyText`.
fn escapeHtmlScalar(w: *StringWriter, s: []const u8, body: bool): WriteStatus {
    let mark: usize = 0;
    let i: usize = 0;
    while (i < s.len) {
        const code = htmlEscapeCode(s[i], body);
        if (code != 0) {
            if (mark < i) {
                const st = w.writeStr(s[mark..i]);
                if (st != WriteStatus.Ok) return st;
            }
            const st = w.writeStr(HTML_ESCAPES[code]);
            if (st != WriteStatus.Ok) return st;
            mark = i + 1;
        }
        i += 1;
    }
    if (mark < s.len) {
        return w.writeStr(s[mark..]);
    }
    return WriteStatus.Ok;
}

/// Writes `s` to `w`, replacing `<`, `>`, `&`, `"`, and `'` with HTML entities.
///
/// Suitable for quoted HTML attributes as well as general HTML content.
pub fn escapeHtml(w: *StringWriter, s: []const u8): WriteStatus {
    return escapeHtmlScalar(w, s, false);
}

/// Writes `s` to `w`, replacing `<`, `>`, and `&` with HTML entities.
///
/// Suitable for HTML body text nodes (not attribute values).
pub fn escapeHtmlBodyText(w: *StringWriter, s: []const u8): WriteStatus {
    return escapeHtmlScalar(w, s, true);
}

/// Writes `s` to `w` with XML-safe entity escaping (`&apos;` instead of `&#39;`).
@cfg(FEATURE_ESCAPE_XML)
pub fn escapeXml(w: *StringWriter, s: []const u8): WriteStatus {
    let mark: usize = 0;
    let i: usize = 0;
    while (i < s.len) {
        const c = s[i];
        let repl: []const u8 = "";
        if (c == '&') {
            repl = "&amp;";
        } else if (c == '<') {
            repl = "&lt;";
        } else if (c == '>') {
            repl = "&gt;";
        } else if (c == '"') {
            repl = "&quot;";
        } else if (c == '\'') {
            repl = "&apos;";
        }
        if (repl.len > 0) {
            if (mark < i) {
                const st = w.writeStr(s[mark..i]);
                if (st != WriteStatus.Ok) return st;
            }
            const st = w.writeStr(repl);
            if (st != WriteStatus.Ok) return st;
            mark = i + 1;
        }
        i += 1;
    }
    if (mark < s.len) {
        return w.writeStr(s[mark..]);
    }
    return WriteStatus.Ok;
}

/// Convenience helper that escapes `s` for HTML attributes into an owned slice.
@cfg(FEATURE_ESCAPE_STD)
pub fn escapeHtmlAlloc(allocator: std.mem.Allocator, s: []const u8): ([]u8)! {
    let w = StringWriter.initCapacity(allocator, s.len);
    errdefer w.deinit();
    const st = escapeHtml(&w, s);
    if (st != WriteStatus.Ok) return error.OutOfMemory;
    return try w.toOwnedSlice();
}

/// Convenience helper that escapes `s` for HTML body text into an owned slice.
@cfg(FEATURE_ESCAPE_STD)
pub fn escapeHtmlBodyTextAlloc(allocator: std.mem.Allocator, s: []const u8): ([]u8)! {
    let w = StringWriter.initCapacity(allocator, s.len);
    errdefer w.deinit();
    const st = escapeHtmlBodyText(&w, s);
    if (st != WriteStatus.Ok) return error.OutOfMemory;
    return try w.toOwnedSlice();
}

/// Convenience helper that escapes `s` as an `href` into an owned slice.
@cfg(FEATURE_ESCAPE_STD)
pub fn escapeHrefAlloc(allocator: std.mem.Allocator, s: []const u8): ([]u8)! {
    let w = StringWriter.initCapacity(allocator, s.len);
    errdefer w.deinit();
    const st = escapeHref(&w, s);
    if (st != WriteStatus.Ok) return error.OutOfMemory;
    return try w.toOwnedSlice();
}
