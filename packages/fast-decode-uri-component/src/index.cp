// Source: npm/fast-decode-uri-component@1.0.1 (https://github.com/delvedor/fast-decode-uri-component, MIT) | Upstream LOC: 115 -> CP LOC: 105 (91.3%)
const std = @import("std");

pub const UTF8_ACCEPT: u8 = 12;
pub const UTF8_REJECT: u8 = 0;

pub const UTF8_DATA: [376]u8 = [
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
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    12, 0, 0, 0, 0, 24, 36, 48, 60, 72, 84, 96,
    0, 12, 12, 12, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 24, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 24, 24, 24, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 24, 24, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 48, 48, 48, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 48, 48, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 48, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0x7F, 0x3F, 0x3F, 0x3F, 0x00, 0x1F, 0x0F, 0x0F, 0x0F, 0x07, 0x07, 0x07,
];

pub fn hexCodeToInt(c: u8, shift: u3) -> u8 {
    if (c >= '0' && c <= '9') { return (c - '0') << shift; }
    if (c >= 'a' && c <= 'f') { return (c - 'a' + 10) << shift; }
    if (c >= 'A' && c <= 'F') { return (c - 'A' + 10) << shift; }
    return 255;
}

pub fn decodeURIComponent(allocator: std.mem.Allocator, uri: []const u8) -> !([]u8)? {
    const first_pct = std.mem.indexOfScalar(u8, uri, '%');
    if (first_pct == null) { return try allocator.dupe(u8, uri); }

    const length = uri.len;
    let decoded: std.ArrayListUnmanaged(u8) = .empty;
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
        const byte_val: u8 = hexCodeToInt(uri[percent_pos + 1], 4) | hexCodeToInt(uri[percent_pos + 2], 0);
        const char_type: u8 = UTF8_DATA[@as(usize, byte_val)];
        state = UTF8_DATA[256 + @as(usize, state) + @as(usize, char_type)];
        codepoint = (codepoint << 6) | @as(u32, byte_val & UTF8_DATA[364 + @as(usize, char_type)]);

        if (state == UTF8_ACCEPT) {
            try decoded.appendSlice(allocator, uri[last..start_of_octets]);
            let utf8_buf: [4]u8 = [0; 4];
            const encoded_len = std.unicode.utf8Encode(@as(u21, @intCast(codepoint)), &utf8_buf) catch {
                decoded.deinit(allocator);
                return null;
            };
            try decoded.appendSlice(allocator, utf8_buf[0..encoded_len]);
            codepoint = 0;
            last = percent_pos + 3;
            if (np := std.mem.indexOfScalarPos(u8, uri, last, '%')) {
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
            if (percent_pos < length && uri[percent_pos] == '%') { continue; }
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

pub fn fastDecodeURIComponent(allocator: std.mem.Allocator, uri: []const u8) -> !([]u8)? {
    return decodeURIComponent(allocator, uri);
}
