// ANSI color formatting primitives (`ANSIStr`, `ANSIBuf`, `ANSIFmt` helpers, ANSI color parsing).
// Ported from `papergrid/src/ansi/{mod.rs, ansi_str.rs, ansi_buf.rs}`.

const std = @import("std");
import { OwnedBytes } from "cap:col";

/// Default ANSI reset sequence (`\x1b[0m`).
pub const ANSI_RESET: []const u8 = "\x1b[0m";

/// Represents a borrowed ANSI color sequence by its prefix and suffix slices.
///
/// Mirrors `papergrid::ansi::ANSIStr<'a>`.
pub struct ANSIStr {
    pub prefix: []const u8 = "",
    pub suffix: []const u8 = "",

    /// Constructs a new `ANSIStr` with the given prefix and suffix.
    pub static fn init(prefix: []const u8, suffix: []const u8): ANSIStr {
        return ANSIStr {
            prefix: prefix,
            suffix: suffix,
        };
    }

    /// Constructs an empty `ANSIStr` with empty prefix and suffix.
    pub static fn empty(): ANSIStr {
        return ANSIStr {
            prefix: "",
            suffix: "",
        };
    }

    /// Constructs a default `ANSIStr` (identical to `empty`).
    pub static fn default(): ANSIStr {
        return ANSIStr.empty();
    }

    /// Constructs an `ANSIStr` with the given prefix and the standard reset suffix `\x1b[0m`.
    pub static fn withReset(prefix: []const u8): ANSIStr {
        if (prefix.len == 0) {
            return ANSIStr.empty();
        }
        return ANSIStr {
            prefix: prefix,
            suffix: ANSI_RESET,
        };
    }

    /// Returns `true` if both prefix and suffix are empty.
    pub fn isEmpty(): bool {
        return _.prefix.len == 0 && _.suffix.len == 0;
    }

    /// Returns the ANSI prefix slice.
    pub fn getPrefix(): []const u8 {
        return _.prefix;
    }

    /// Returns the ANSI suffix slice.
    pub fn getSuffix(): []const u8 {
        return _.suffix;
    }

    /// Writes the ANSI prefix to `out`.
    pub fn fmtAnsiPrefix(alloc: std.mem.Allocator, out: *OwnedBytes): !void {
        * = alloc;
        if (_.prefix.len > 0) {
            try out.appendSlice(_.prefix);
        }
    }

    /// Writes the ANSI suffix to `out`.
    pub fn fmtAnsiSuffix(alloc: std.mem.Allocator, out: *OwnedBytes): !void {
        * = alloc;
        if (_.suffix.len > 0) {
            try out.appendSlice(_.suffix);
        }
    }

    /// Wraps `text` with this ANSI prefix and suffix into `out`.
    pub fn fmtWrapped(alloc: std.mem.Allocator, out: *OwnedBytes, text: []const u8): !void {
        try _.fmtAnsiPrefix(alloc, out);
        try out.appendSlice(text);
        try _.fmtAnsiSuffix(alloc, out);
    }

    /// Compares two `ANSIStr` values for exact equality.
    pub fn eql(other: ANSIStr): bool {
        return std.mem.eql(u8, _.prefix, other.prefix) && std.mem.eql(u8, _.suffix, other.suffix);
    }

    /// Lexicographical ordering comparison between two `ANSIStr` values.
    pub fn order(other: ANSIStr): std.math.Order {
        const p_ord = std.mem.order(u8, _.prefix, other.prefix);
        if (p_ord != .eq) {
            return p_ord;
        }
        return std.mem.order(u8, _.suffix, other.suffix);
    }

    /// Converts this `ANSIStr` into an owned `ANSIBuf`.
    pub fn toOwned(alloc: std.mem.Allocator): !ANSIBuf {
        return try ANSIBuf.init(alloc, _.prefix, _.suffix);
    }

    /// Converts this `ANSIStr` into a non-owning `ANSIBuf` view (borrowing the same slices).
    pub fn toBufView(): ANSIBuf {
        return ANSIBuf.borrowed(_.prefix, _.suffix);
    }
}

/// Represents an owned (or optionally borrowed) ANSI color sequence by prefix and suffix.
///
/// Mirrors `papergrid::ansi::ANSIBuf`.
pub struct ANSIBuf {
    pub prefix: []const u8 = "",
    pub suffix: []const u8 = "",
    pub owned_prefix: ([]u8)? = null,
    pub owned_suffix: ([]u8)? = null,

    /// Constructs an empty `ANSIBuf`.
    pub static fn empty(): ANSIBuf {
        return ANSIBuf {};
    }

    /// Constructs a default (empty) `ANSIBuf`.
    pub static fn default(): ANSIBuf {
        return ANSIBuf {};
    }

    /// Constructs an owned `ANSIBuf` by duplicating `prefix` and `suffix`.
    pub static fn init(alloc: std.mem.Allocator, prefix: []const u8, suffix: []const u8): !ANSIBuf {
        let owned_p: ([]u8)? = null;
        let p_slice: []const u8 = "";
        if (prefix.len > 0) {
            const dup_p = try unsafe { alloc.dupe(u8, prefix) };
            owned_p = dup_p;
            p_slice = dup_p;
        }

        let owned_s: ([]u8)? = null;
        let s_slice: []const u8 = "";
        if (suffix.len > 0) {
            const dup_s = unsafe { alloc.dupe(u8, suffix) } catch |e| {
                if (p := owned_p) {
                    unsafe { alloc.free(p); }
                }
                return e;
            };
            owned_s = dup_s;
            s_slice = dup_s;
        }

        return ANSIBuf {
            prefix: p_slice,
            suffix: s_slice,
            owned_prefix: owned_p,
            owned_suffix: owned_s,
        };
    }

    /// Constructs an `ANSIBuf` referencing static/borrowed slices without allocating.
    pub static fn borrowed(prefix: []const u8, suffix: []const u8): ANSIBuf {
        return ANSIBuf {
            prefix: prefix,
            suffix: suffix,
            owned_prefix: null,
            owned_suffix: null,
        };
    }

    /// Constructs an `ANSIBuf` from an `ANSIStr` by duplicating its prefix and suffix.
    pub static fn fromAnsiStr(alloc: std.mem.Allocator, s: ANSIStr): !ANSIBuf {
        return try ANSIBuf.init(alloc, s.prefix, s.suffix);
    }

    /// Constructs an `ANSIBuf` with a prefix and the standard `\x1b[0m` reset suffix.
    pub static fn withReset(alloc: std.mem.Allocator, prefix: []const u8): !ANSIBuf {
        if (prefix.len == 0) {
            return ANSIBuf.empty();
        }
        return try ANSIBuf.init(alloc, prefix, ANSI_RESET);
    }

    /// Parses an ANSI-styled string (e.g. `"\x1b[31mhello\x1b[0m"`) and extracts its
    /// leading ANSI prefix and trailing ANSI suffix into an `ANSIBuf`.
    /// Returns `null` if no ANSI escape sequence is found.
    pub static fn parseFromStr(alloc: std.mem.Allocator, value: []const u8): !(ANSIBuf?) {
        const parsed = parseAnsiColorSlices(value) orelse return null;
        return try ANSIBuf.init(alloc, parsed.prefix, parsed.suffix);
    }

    /// Releases any owned heap memory held by this `ANSIBuf`.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (p := _.owned_prefix) {
            unsafe { alloc.free(p); }
            _.owned_prefix = null;
        }
        if (s := _.owned_suffix) {
            unsafe { alloc.free(s); }
            _.owned_suffix = null;
        }
        _.prefix = "";
        _.suffix = "";
    }

    /// Clones this `ANSIBuf` using `alloc`.
    pub fn clone(alloc: std.mem.Allocator): !ANSIBuf {
        return try ANSIBuf.init(alloc, _.prefix, _.suffix);
    }

    /// Returns `true` if both prefix and suffix are empty.
    pub fn isEmpty(): bool {
        return _.prefix.len == 0 && _.suffix.len == 0;
    }

    /// Returns the ANSI prefix slice.
    pub fn getPrefix(): []const u8 {
        return _.prefix;
    }

    /// Returns the ANSI suffix slice.
    pub fn getSuffix(): []const u8 {
        return _.suffix;
    }

    /// Returns a borrowed `ANSIStr` view of this buffer.
    pub fn asRef(): ANSIStr {
        return ANSIStr.init(_.prefix, _.suffix);
    }

    /// Writes the ANSI prefix to `out`.
    pub fn fmtAnsiPrefix(alloc: std.mem.Allocator, out: *OwnedBytes): !void {
        * = alloc;
        if (_.prefix.len > 0) {
            try out.appendSlice(_.prefix);
        }
    }

    /// Writes the ANSI suffix to `out`.
    pub fn fmtAnsiSuffix(alloc: std.mem.Allocator, out: *OwnedBytes): !void {
        * = alloc;
        if (_.suffix.len > 0) {
            try out.appendSlice(_.suffix);
        }
    }

    /// Wraps `text` with this ANSI prefix and suffix into `out`.
    pub fn fmtWrapped(alloc: std.mem.Allocator, out: *OwnedBytes, text: []const u8): !void {
        try _.fmtAnsiPrefix(alloc, out);
        try out.appendSlice(text);
        try _.fmtAnsiSuffix(alloc, out);
    }

    /// Compares two `ANSIBuf` values for equality by their prefix and suffix bytes.
    pub fn eql(other: ANSIBuf): bool {
        return std.mem.eql(u8, _.prefix, other.prefix) && std.mem.eql(u8, _.suffix, other.suffix);
    }

    /// Compares this `ANSIBuf` with an `ANSIStr`.
    pub fn eqlStr(other: ANSIStr): bool {
        return std.mem.eql(u8, _.prefix, other.prefix) && std.mem.eql(u8, _.suffix, other.suffix);
    }

    /// Lexicographical ordering comparison between two `ANSIBuf` values.
    pub fn order(other: ANSIBuf): std.math.Order {
        return _.asRef().order(other.asRef());
    }
}

/// Scans a single ANSI escape sequence starting at `data[start]`.
/// Supports CSI (`ESC [ ... final`), OSC (`ESC ] ... BEL/ST`), and 2-byte escapes (`ESC X`).
/// Returns the byte length of the escape sequence, or `0` if `data[start]` is not `ESC` (`0x1b`).
pub fn scanAnsiSequence(data: []const u8, start: usize): usize {
    if (start >= data.len || data[start] != 0x1b) {
        return 0;
    }
    if (start + 1 >= data.len) {
        return 1;
    }

    const next = data[start + 1];
    // CSI sequence: ESC [ <params 0x30..0x3F>* <interm 0x20..0x2F>* <final 0x40..0x7E>
    if (next == '[') {
        let i: usize = start + 2;
        while (i < data.len) {
            const b = data[i];
            i += 1;
            if (b >= 0x40 && b <= 0x7e) {
                return i - start;
            }
        }
        return data.len - start;
    }

    // OSC sequence: ESC ] ... (BEL 0x07 | ST ESC \)
    if (next == ']') {
        let i: usize = start + 2;
        while (i < data.len) {
            const b = data[i];
            if (b == 0x07) {
                return (i + 1) - start;
            }
            if (b == 0x1b && i + 1 < data.len && data[i + 1] == '\\') {
                return (i + 2) - start;
            }
            i += 1;
        }
        return data.len - start;
    }

    // DCS / SOS / PM / APC string terminated by ST (ESC \)
    if (next == 'P' || next == 'X' || next == '^' || next == '_') {
        let i: usize = start + 2;
        while (i < data.len) {
            if (data[i] == 0x1b && i + 1 < data.len && data[i + 1] == '\\') {
                return (i + 2) - start;
            }
            i += 1;
        }
        return data.len - start;
    }

    // 2-byte escape sequence
    return 2;
}

/// Parses an ANSI-decorated string into its leading prefix and trailing suffix `ANSIStr`.
/// Returns `null` if the string does not contain any ANSI sequences.
pub fn parseAnsiColorSlices(s: []const u8): ANSIStr? {
    if (!hasAnsi(s)) {
        return null;
    }

    // Collect consecutive leading ANSI sequences as prefix.
    let prefix_end: usize = 0;
    while (prefix_end < s.len) {
        const seq_len = scanAnsiSequence(s, prefix_end);
        if (seq_len == 0) {
            break;
        }
        prefix_end += seq_len;
    }

    // Find the trailing ANSI sequences after the last non-ANSI byte.
    let i: usize = prefix_end;
    let last_text_end: usize = prefix_end;
    while (i < s.len) {
        const seq_len = scanAnsiSequence(s, i);
        if (seq_len > 0) {
            i += seq_len;
        } else {
            i += 1;
            last_text_end = i;
        }
    }

    const prefix = s[0..prefix_end];
    const suffix = if (last_text_end < s.len) s[last_text_end..s.len] else ANSI_RESET;
    if (prefix.len == 0 && last_text_end >= s.len) {
        return null;
    }

    return ANSIStr.init(prefix, suffix);
}

/// Returns `true` if `s` contains any ANSI escape sequences (`ESC` / `0x1b` or C1 CSI `0x9b`).
pub fn hasAnsi(s: []const u8): bool {
    for (b of s) {
        if (b == 0x1b || b == 0x9b) {
            return true;
        }
    }
    return false;
}

/// Strips all ANSI escape sequences from `src` into `out`, returning the written slice,
/// or `null` if `out` is too small.
pub fn stripAnsi(src: []const u8, out: []u8): ([]const u8)? {
    let i: usize = 0;
    let w: usize = 0;
    while (i < src.len) {
        if (src[i] == 0x1b) {
            const seq_len = scanAnsiSequence(src, i);
            i += if (seq_len > 0) seq_len else 1;
            continue;
        }
        if (w >= out.len) {
            return null;
        }
        out[w] = src[i];
        w += 1;
        i += 1;
    }
    return out[0..w];
}

/// Returns `true` if `s` contains any ANSI escape sequences.
pub fn containsAnsi(s: []const u8): bool {
    return hasAnsi(s);
}

/// Strips ANSI escape sequences from `s` into an `alloc`-allocated buffer.
pub fn stripAnsiAlloc(alloc: std.mem.Allocator, s: []const u8): ![]u8 {
    let out = OwnedBytes.init(alloc);
    if (s.len == 0) {
        return try out.toOwnedSlice();
    }
    try out.reserve(s.len);
    let i: usize = 0;
    while (i < s.len) {
        if (s[i] == 0x1b) {
            const seq_len = scanAnsiSequence(s, i);
            i += if (seq_len > 0) seq_len else 1;
            continue;
        }
        try out.appendByte(s[i]);
        i += 1;
    }
    return try out.toOwnedSlice();
}

/// Tracks the currently active ANSI color state during buffered line/border rendering.
pub struct ActiveColor {
    pub current: ANSIStr? = null,

    pub static fn init(): ActiveColor {
        return ActiveColor { current: null };
    }
}

/// Helper to transition active ANSI color state during buffered border/line rendering.
/// If `next_color` differs from `used_color.current`, emits the old suffix (if any) and the new prefix (if any).
pub fn prepareAnsiColoring(
    alloc: std.mem.Allocator,
    out: *OwnedBytes,
    next_color: ANSIStr?,
    used_color: *ActiveColor,
): !void {
    if (clr := next_color) {
        if (clr.isEmpty()) {
            if (prev := used_color.current) {
                try prev.fmtAnsiSuffix(alloc, out);
                used_color.current = null;
            }
            return;
        }
        if (prev := used_color.current) {
            if (!prev.eql(clr)) {
                try prev.fmtAnsiSuffix(alloc, out);
                try clr.fmtAnsiPrefix(alloc, out);
                used_color.current = clr;
            }
        } else {
            try clr.fmtAnsiPrefix(alloc, out);
            used_color.current = clr;
        }
    } else {
        if (prev := used_color.current) {
            try prev.fmtAnsiSuffix(alloc, out);
            used_color.current = null;
        }
    }
}

/// Flushes any active ANSI color suffix in `used_color` and resets it to `null`.
pub fn finishAnsiColoring(
    alloc: std.mem.Allocator,
    out: *OwnedBytes,
    used_color: *ActiveColor,
): !void {
    if (prev := used_color.current) {
        try prev.fmtAnsiSuffix(alloc, out);
        used_color.current = null;
    }
}
