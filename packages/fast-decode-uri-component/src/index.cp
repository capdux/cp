// Source: npm/fast-decode-uri-component@1.0.1 (https://github.com/delvedor/fast-decode-uri-component, MIT) | Upstream LOC: 115 -> CP LOC: 162 (140.9%)

const std = @import("std");

/// UTF-8 DFA acceptance state (Bjoern Hoehrmann UTF-8 decoder).
pub const UTF8_ACCEPT: u8 = 12;

/// UTF-8 DFA rejection state (invalid UTF-8 byte sequence).
pub const UTF8_REJECT: u8 = 0;

/// Combined UTF-8 DFA lookup table:
/// - `[0..256]`: maps each byte to a character class transition.
/// - `[256..364]`: maps `(state + class)` to the next DFA state.
/// - `[364..376]`: maps each character class to the bitmask applied to the byte.
pub const UTF8_DATA: [376]u8 = [
    // The first part of the table maps bytes to character class transitions.
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2,
    3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3,
    3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3,
    4, 4, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5,
    5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5,
    6, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 8, 7, 7,
    10, 9, 9, 9, 11, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4,

    // The second part of the table maps a state to a new state when adding a
    // transition.
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    12, 0, 0, 0, 0, 24, 36, 48, 60, 72, 84, 96,
    0, 12, 12, 12, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 24, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 24, 24, 24, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 24, 24, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 48, 48, 48, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 48, 48, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 48, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,

    // The third part maps the current transition to a mask that needs to apply
    // to the byte.
    0x7F, 0x3F, 0x3F, 0x3F, 0x00, 0x1F, 0x0F, 0x0F, 0x0F, 0x07, 0x07, 0x07,
];

/// Convert an ASCII hexadecimal character (`0-9`, `a-f`, `A-F`) to an integer
/// shifted left by `shift` bits. Returns `255` for any non-hex character
/// (mirrors `hexCodeToInt(c, shift)` in npm `fast-decode-uri-component@1.0.1`).
pub fn hexCodeToInt(c: u8, shift: u3) -> u8 {
    if (c >= '0' && c <= '9') {
        return (c - '0') << shift;
    }
    if (c >= 'a' && c <= 'f') {
        return (c - 'a' + 10) << shift;
    }
    if (c >= 'A' && c <= 'F') {
        return (c - 'A' + 10) << shift;
    }
    return 255;
}

/// Find the index of the first `'%'` byte in `uri` starting at `start`,
/// or `null` if none is found.
fn findPercent(uri: []const u8, start: usize) -> usize? {
    let i: usize = start;
    while (i < uri.len) {
        if (uri[i] == '%') {
            return i;
        }
        i += 1;
    }
    return null;
}

/// Fast and safe `decodeURIComponent` that returns `null` instead of throwing
/// on malformed percent-encoding or invalid UTF-8 sequences.
///
/// Mirrors the default export `decodeURIComponent(uri)` from npm
/// `fast-decode-uri-component@1.0.1`.
/// Caller owns the returned slice when non-null and must free it with `allocator.free(...)`.
pub fn decodeURIComponent(allocator: std.mem.Allocator, uri: []const u8) -> !([]u8)? {
    const first_pct = findPercent(uri, 0);
    if (first_pct == null) {
        return try allocator.dupe(u8, uri);
    }

    const length = uri.len;
    let decoded: std.ArrayListUnmanaged(u8) = .{};
    errdefer decoded.deinit(allocator);

    let last: usize = 0;
    let codepoint: u32 = 0;
    let percent_pos: usize = first_pct.?;
    let start_of_octets: usize = percent_pos;
    let state: u8 = UTF8_ACCEPT;
    let has_more: bool = true;

    while (has_more && percent_pos < length) {
        if (percent_pos + 2 >= length) {
            decoded.deinit(allocator);
            return null;
        }

        const high = hexCodeToInt(uri[percent_pos + 1], 4);
        const low = hexCodeToInt(uri[percent_pos + 2], 0);
        const byte_val: u8 = high | low;
        const char_type: u8 = UTF8_DATA[@as(usize, byte_val)];
        state = UTF8_DATA[256 + @as(usize, state) + @as(usize, char_type)];
        const mask = UTF8_DATA[364 + @as(usize, char_type)];
        codepoint = (codepoint << 6) | @as(u32, byte_val & mask);

        if (state == UTF8_ACCEPT) {
            try decoded.appendSlice(allocator, uri[last..start_of_octets]);

            let utf8_buf: [4]u8 = [0; 4];
            const cp: u21 = @as(u21, @intCast(codepoint));
            const encoded_len = std.unicode.utf8Encode(cp, &utf8_buf) catch {
                decoded.deinit(allocator);
                return null;
            };
            try decoded.appendSlice(allocator, utf8_buf[0..encoded_len]);

            codepoint = 0;
            last = percent_pos + 3;
            const next_pct = findPercent(uri, last);
            if (np := next_pct) {
                percent_pos = np;
                start_of_octets = np;
            } else {
                has_more = false;
            }
        } else if (state == UTF8_REJECT) {
            decoded.deinit(allocator);
            return null;
        } else {
            percent_pos += 3;
            if (percent_pos < length && uri[percent_pos] == '%') {
                continue;
            }
            decoded.deinit(allocator);
            return null;
        }
    }

    if (state != UTF8_ACCEPT) {
        decoded.deinit(allocator);
        return null;
    }

    try decoded.appendSlice(allocator, uri[last..length]);
    return try decoded.toOwnedSlice(allocator);
}

/// Alias for `decodeURIComponent` matching the npm package name.
pub fn fastDecodeURIComponent(allocator: std.mem.Allocator, uri: []const u8) -> !([]u8)? {
    return decodeURIComponent(allocator, uri);
}
