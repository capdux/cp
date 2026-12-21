// Source: crates.io/escape8259@0.5.4 (https://github.com/ericseppanen/escape8259, MIT) | Upstream LOC: 475 -> CP LOC: 398 (83.8%)
//
// Pure CP 1:1 port of crates.io/escape8259@0.5.4
// RFC 8259 compliant JSON string escaping and un-escaping, including full
// UTF-16 surrogate pair decoding (\uD800..\uDFFF) and zero-allocation fast paths.

const std = @import("std");

/// Error returned when an input string violates RFC 8259 string escaping rules.
pub err UnescapeError {
    FailedRfc8259Unescape,
    OutOfMemory,
}

/// Human-readable message matching upstream `Display for UnescapeError`.
pub fn unescapeErrorMessage(): []const u8 {
    return "failed rfc8259 unescape";
}

/// Copy-on-write string result matching upstream `Cow<'a, str>` returned by
/// `escape_str` and `unescape_str`.
pub struct CowStr {
    data: []const u8;
    owned: bool;

    /// Constructs a borrowed `CowStr` referencing the original input slice.
    pub static fn borrowed(s: []const u8): CowStr {
        return CowStr { data: s, owned: false };
    }

    /// Constructs an owned `CowStr` backed by a newly allocated buffer.
    pub static fn fromOwned(s: []const u8): CowStr {
        return CowStr { data: s, owned: true };
    }

    /// Returns the string contents as a byte slice.
    pub fn asStr(): []const u8 {
        return _.data;
    }

    /// Returns true if the string was allocated rather than borrowed.
    pub fn isOwned(): bool {
        return _.owned;
    }

    /// Frees the underlying buffer if and only if this `CowStr` is owned.
    pub fn deinit(allocator: std.mem.Allocator) {
        if (_.owned) {
            unsafe { allocator.free(_.data); }
        }
    }
}

/// Returns true if Unicode scalar `cp` is allowed unescaped in an RFC 8259 string:
/// `%x20-21 / %x23-5B / %x5D-10FFFF` (i.e., everything >= 0x20 except `"` and `\`).
pub fn isSafeChar(cp: u21): bool {
    if (cp >= 0x20 and cp <= 0x21) return true;
    if (cp >= 0x23 and cp <= 0x5B) return true;
    if (cp >= 0x5D and cp <= 0x10FFFF) return true;
    return false;
}

/// Fast ASCII-aware check whether byte `b` is safe unescaped (non-ASCII UTF-8
/// lead/continuation bytes >= 0x80 are always part of scalar >= 0x80 which is safe).
fn isSafeByte(b: u8): bool {
    if (b >= 0x80) return true;
    if (b >= 0x20 and b != 0x22 and b != 0x5C) return true;
    return false;
}

/// Finds the byte offset of the first character that is NOT RFC 8259 safe,
/// or `null` if the entire string is safe as-is.
pub fn findFirstUnsafe(s: []const u8): usize? {
    let i: usize = 0;
    while (i < s.len) {
        if (!isSafeByte(s[i])) {
            return i;
        }
        i += 1;
    }
    return null;
}

/// Encodes a Unicode scalar codepoint `cp` as UTF-8 and appends it to `out`.
fn appendCodepoint(out: *std.ArrayListUnmanaged(u8), allocator: std.mem.Allocator, cp: u21): void! {
    let buf: [4]u8 = undefined;
    const n = std.unicode.utf8Encode(cp, &buf) catch {
        return UnescapeError.FailedRfc8259Unescape;
    };
    out.appendSlice(allocator, buf[0..n]) catch {
        return UnescapeError.OutOfMemory;
    };
}

/// Internal accumulator that buffers output bytes and stashes high UTF-16
/// surrogates (`0xD800..=0xDBFF`) until paired with a low surrogate.
struct UnescapeState {
    out: std.ArrayListUnmanaged(u8);
    stash: u16;
    allocator: std.mem.Allocator;

    pub static fn init(allocator: std.mem.Allocator): UnescapeState {
        return UnescapeState {
            out: std.ArrayListUnmanaged(u8).empty,
            stash: 0,
            allocator: allocator,
        };
    }

    pub static fn fromSlice(allocator: std.mem.Allocator, prefix: []const u8): UnescapeState! {
        let st = UnescapeState.init(allocator);
        if (prefix.len > 0) {
            st.out.appendSlice(allocator, prefix) catch {
                return UnescapeError.OutOfMemory;
            };
        }
        return st;
    }

    pub fn deinit(*_) {
        _.out.deinit(_.allocator);
    }

    /// Appends an already-decoded Unicode scalar value. Fails if a high
    /// surrogate is pending in `stash`.
    pub fn pushChar(*_, cp: u21): void! {
        if (_.stash != 0) {
            return UnescapeError.FailedRfc8259Unescape;
        }
        try appendCodepoint(&_.out, _.allocator, cp);
    }

    /// Appends a single ASCII byte. Fails if a high surrogate is pending.
    pub fn pushByte(*_, b: u8): void! {
        if (_.stash != 0) {
            return UnescapeError.FailedRfc8259Unescape;
        }
        _.out.append(_.allocator, b) catch {
            return UnescapeError.OutOfMemory;
        };
    }

    /// Pushes a 16-bit `\uXXXX` code unit, handling UTF-16 surrogate pairs
    /// identically to Rust's `std::char::decode_utf16`.
    pub fn pushU16(*_, x: u16): void! {
        const is_surrogate = x >= 0xD800 and x <= 0xDFFF;
        if (_.stash == 0 and !is_surrogate) {
            const cp: u21 = x as u21;
            try appendCodepoint(&_.out, _.allocator, cp);
            return;
        }
        if (_.stash == 0 and is_surrogate) {
            // Only high surrogates (0xD800..=0xDBFF) can start a pair;
            // a lone low surrogate (0xDC00..=0xDFFF) will fail on next char or finalize.
            _.stash = x;
            return;
        }
        if (_.stash != 0 and !is_surrogate) {
            return UnescapeError.FailedRfc8259Unescape;
        }
        // Both stash and x are in surrogate range: validate high + low pair
        const hi = _.stash;
        if (hi < 0xD800 or hi > 0xDBFF or x < 0xDC00 or x > 0xDFFF) {
            return UnescapeError.FailedRfc8259Unescape;
        }
        const hi_part: u32 = ((hi - 0xD800) as u32) << 10;
        const lo_part: u32 = (x - 0xDC00) as u32;
        const scalar: u21 = (0x10000 + hi_part + lo_part) as u21;
        try appendCodepoint(&_.out, _.allocator, scalar);
        _.stash = 0;
    }

    /// Validates that no unpaired surrogate remains and returns the owned slice.
    pub fn finalize(*_): []u8! {
        if (_.stash != 0) {
            return UnescapeError.FailedRfc8259Unescape;
        }
        const slice = _.out.toOwnedSlice(_.allocator) catch {
            return UnescapeError.OutOfMemory;
        };
        return slice;
    }
}

/// Converts a single ASCII hex digit byte to `0..15`, or `null` if invalid.
fn hexDigitValue(b: u8): u16? {
    if (b >= '0' and b <= '9') return (b - '0') as u16;
    if (b >= 'a' and b <= 'f') return (b - 'a' + 10) as u16;
    if (b >= 'A' and b <= 'F') return (b - 'A' + 10) as u16;
    return null;
}

/// Parses 4 ASCII hex digits starting at `s[pos.*..]` into a `u16`, advancing `pos.*` by 4.
fn parseU16(s: []const u8, pos: *usize): u16! {
    if (pos.* + 4 > s.len) {
        return UnescapeError.FailedRfc8259Unescape;
    }
    let val: u16 = 0;
    let k: usize = 0;
    while (k < 4) {
        const d = hexDigitValue(s[pos.* + k]) orelse {
            return UnescapeError.FailedRfc8259Unescape;
        };
        val = (val << 4) | d;
        k += 1;
    }
    pos.* += 4;
    return val;
}

/// Decodes one UTF-8 scalar value from `s[pos.*..]`, advancing `pos.*`.
fn nextUtf8Scalar(s: []const u8, pos: *usize): u21! {
    const b0 = s[pos.*];
    if (b0 < 0x80) {
        pos.* += 1;
        return b0 as u21;
    }
    const seq_len = std.unicode.utf8ByteSequenceLength(b0) catch {
        return UnescapeError.FailedRfc8259Unescape;
    };
    if (pos.* + seq_len > s.len) {
        return UnescapeError.FailedRfc8259Unescape;
    }
    const cp = std.unicode.utf8Decode(s[pos.* .. pos.* + seq_len]) catch {
        return UnescapeError.FailedRfc8259Unescape;
    };
    pos.* += seq_len;
    return cp;
}

/// Core RFC 8259 unescape loop operating on `state` and `remaining`.
fn unescapeInner(state: *UnescapeState, s: []const u8): []u8! {
    let pos: usize = 0;

    while (pos < s.len) {
        const cp = try nextUtf8Scalar(s, &pos);
        if (cp == '\\') {
            if (pos >= s.len) {
                return UnescapeError.FailedRfc8259Unescape;
            }
            const d = try nextUtf8Scalar(s, &pos);
            if (d == '"' or d == '\\' or d == '/') {
                try state.pushByte(d as u8);
            } else if (d == 'b') {
                try state.pushByte(0x08);
            } else if (d == 'f') {
                try state.pushByte(0x0C);
            } else if (d == 'n') {
                try state.pushByte(0x0A);
            } else if (d == 'r') {
                try state.pushByte(0x0D);
            } else if (d == 't') {
                try state.pushByte(0x09);
            } else if (d == 'u') {
                const val = try parseU16(s, &pos);
                try state.pushU16(val);
            } else {
                return UnescapeError.FailedRfc8259Unescape;
            }
        } else if (isSafeChar(cp)) {
            try state.pushChar(cp);
        } else {
            return UnescapeError.FailedRfc8259Unescape;
        }
    }

    return try state.finalize();
}

/// Un-escapes an RFC 8259 string, always returning a freshly allocated owned slice.
pub fn unescape(allocator: std.mem.Allocator, s: []const u8): []u8! {
    let state = UnescapeState.init(allocator);
    errdefer state.deinit();
    return try unescapeInner(&state, s);
}

/// Un-escapes an RFC 8259 string with a zero-allocation fast path when no
/// escape sequences or unsafe characters are present.
pub fn unescapeStr(allocator: std.mem.Allocator, s: []const u8): CowStr! {
    if (idx := findFirstUnsafe(s)) {
        const safe = s[0..idx];
        const remaining = s[idx..s.len];
        let state = try UnescapeState.fromSlice(allocator, safe);
        errdefer state.deinit();
        const owned_str = try unescapeInner(&state, remaining);
        return CowStr.fromOwned(owned_str);
    }
    return CowStr.borrowed(s);
}

/// Un-escapes an RFC 8259 string into an owned slice, copying the safe prefix
/// in bulk before processing the first escape sequence.
pub fn unescapeString(allocator: std.mem.Allocator, s: []const u8): []u8! {
    if (idx := findFirstUnsafe(s)) {
        const safe = s[0..idx];
        const remaining = s[idx..s.len];
        let state = try UnescapeState.fromSlice(allocator, safe);
        errdefer state.deinit();
        return try unescapeInner(&state, remaining);
    }
    return unsafe { allocator.dupe(u8, s) } catch {
        return UnescapeError.OutOfMemory;
    };
}

/// Appends the RFC 8259 escape sequence for an unsafe ASCII byte (`0x00..0x1F`, `"`, `\`).
fn forceEscapeByte(b: u8, out: *std.ArrayListUnmanaged(u8), allocator: std.mem.Allocator): void! {
    if (b == 0x08) {
        try out.appendSlice(allocator, "\\b");
    } else if (b == 0x09) {
        try out.appendSlice(allocator, "\\t");
    } else if (b == 0x0A) {
        try out.appendSlice(allocator, "\\n");
    } else if (b == 0x0C) {
        try out.appendSlice(allocator, "\\f");
    } else if (b == 0x0D) {
        try out.appendSlice(allocator, "\\r");
    } else if (b == 0x22) {
        try out.appendSlice(allocator, "\\\"");
    } else if (b == 0x5C) {
        try out.appendSlice(allocator, "\\\\");
    } else {
        if (b >= 0x20) {
            @panic("forceEscapeByte: unnecessary encoding requested");
        }
        const hex = "0123456789abcdef";
        const hi: usize = ((b >> 4) & 0x0F) as usize;
        const lo: usize = (b & 0x0F) as usize;
        let buf: [6]u8 = undefined;
        buf[0] = '\\';
        buf[1] = 'u';
        buf[2] = '0';
        buf[3] = '0';
        buf[4] = hex[hi];
        buf[5] = hex[lo];
        try out.appendSlice(allocator, buf[0..6]);
    }
}

/// Escapes `s` according to RFC 8259, always returning a freshly allocated owned slice.
pub fn escape(allocator: std.mem.Allocator, s: []const u8): []u8! {
    let out = std.ArrayListUnmanaged(u8).empty;
    let i: usize = 0;
    while (i < s.len) {
        const b = s[i];
        if (isSafeByte(b)) {
            try out.append(allocator, b);
        } else {
            try forceEscapeByte(b, &out, allocator);
        }
        i += 1;
    }
    return try out.toOwnedSlice(allocator);
}

/// Escapes `s` according to RFC 8259 with a zero-allocation fast path when
/// all characters in `s` are already safe.
pub fn escapeStr(allocator: std.mem.Allocator, s: []const u8): CowStr! {
    const first_idx = findFirstUnsafe(s) orelse {
        return CowStr.borrowed(s);
    };
    let out = std.ArrayListUnmanaged(u8).empty;
    try out.ensureTotalCapacity(allocator, s.len + 10);
    try out.appendSlice(allocator, s[0..first_idx]);
    let i: usize = first_idx;
    while (i < s.len) {
        const b = s[i];
        if (isSafeByte(b)) {
            try out.append(allocator, b);
        } else {
            try forceEscapeByte(b, &out, allocator);
        }
        i += 1;
    }
    const owned_str = try out.toOwnedSlice(allocator);
    return CowStr.fromOwned(owned_str);
}

/// Escapes `s` into an owned slice, copying the safe prefix in bulk.
pub fn escapeString(allocator: std.mem.Allocator, s: []const u8): []u8! {
    const first_idx = findFirstUnsafe(s) orelse {
        return try unsafe { allocator.dupe(u8, s) };
    };
    let out = std.ArrayListUnmanaged(u8).empty;
    try out.ensureTotalCapacity(allocator, s.len + 10);
    try out.appendSlice(allocator, s[0..first_idx]);
    let i: usize = first_idx;
    while (i < s.len) {
        const b = s[i];
        if (isSafeByte(b)) {
            try out.append(allocator, b);
        } else {
            try forceEscapeByte(b, &out, allocator);
        }
        i += 1;
    }
    return try out.toOwnedSlice(allocator);
}
