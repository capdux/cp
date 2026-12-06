// Source: npm/cluster-key-slot@1.1.2 (https://github.com/Salakar/cluster-key-slot, Apache-2.0) | Upstream LOC: 166 -> CP LOC: 180 (108.4%)

// CRC16 implementation according to CCITT standards.
//
// Note by @antirez: this is actually the XMODEM CRC 16 algorithm, using the
// following parameters:
//
// Name                       : "XMODEM", also known as "ZMODEM", "CRC-16/ACORN"
// Width                      : 16 bit
// Poly                       : 1021 (That is actually x^16 + x^12 + x^5 + 1)
// Initialization             : 0000
// Reflect Input byte         : False
// Reflect Output CRC         : False
// Xor constant to output CRC : 0000
// Output for "123456789"     : 31C3

const std = @import("std");

/// Total number of Redis Cluster hash slots (2^14 = 16384).
pub const SLOT_COUNT: u16 = 16384;

/// Bitmask for modulo 16384 (`0x3FFF`).
pub const SLOT_MASK: u16 = 0x3FFF;

/// 256-entry CRC-16/XMODEM lookup table (polynomial 0x1021).
pub const LOOKUP: [256]u16 = [
    0x0000, 0x1021, 0x2042, 0x3063, 0x4084, 0x50a5, 0x60c6, 0x70e7,
    0x8108, 0x9129, 0xa14a, 0xb16b, 0xc18c, 0xd1ad, 0xe1ce, 0xf1ef,
    0x1231, 0x0210, 0x3273, 0x2252, 0x52b5, 0x4294, 0x72f7, 0x62d6,
    0x9339, 0x8318, 0xb37b, 0xa35a, 0xd3bd, 0xc39c, 0xf3ff, 0xe3de,
    0x2462, 0x3443, 0x0420, 0x1401, 0x64e6, 0x74c7, 0x44a4, 0x5485,
    0xa56a, 0xb54b, 0x8528, 0x9509, 0xe5ee, 0xf5cf, 0xc5ac, 0xd58d,
    0x3653, 0x2672, 0x1611, 0x0630, 0x76d7, 0x66f6, 0x5695, 0x46b4,
    0xb75b, 0xa77a, 0x9719, 0x8738, 0xf7df, 0xe7fe, 0xd79d, 0xc7bc,
    0x48c4, 0x58e5, 0x6886, 0x78a7, 0x0840, 0x1861, 0x2802, 0x3823,
    0xc9cc, 0xd9ed, 0xe98e, 0xf9af, 0x8948, 0x9969, 0xa90a, 0xb92b,
    0x5af5, 0x4ad4, 0x7ab7, 0x6a96, 0x1a71, 0x0a50, 0x3a33, 0x2a12,
    0xdbfd, 0xcbdc, 0xfbbf, 0xeb9e, 0x9b79, 0x8b58, 0xbb3b, 0xab1a,
    0x6ca6, 0x7c87, 0x4ce4, 0x5cc5, 0x2c22, 0x3c03, 0x0c60, 0x1c41,
    0xedae, 0xfd8f, 0xcdec, 0xddcd, 0xad2a, 0xbd0b, 0x8d68, 0x9d49,
    0x7e97, 0x6eb6, 0x5ed5, 0x4ef4, 0x3e13, 0x2e32, 0x1e51, 0x0e70,
    0xff9f, 0xefbe, 0xdfdd, 0xcffc, 0xbf1b, 0xaf3a, 0x9f59, 0x8f78,
    0x9188, 0x81a9, 0xb1ca, 0xa1eb, 0xd10c, 0xc12d, 0xf14e, 0xe16f,
    0x1080, 0x00a1, 0x30c2, 0x20e3, 0x5004, 0x4025, 0x7046, 0x6067,
    0x83b9, 0x9398, 0xa3fb, 0xb3da, 0xc33d, 0xd31c, 0xe37f, 0xf35e,
    0x02b1, 0x1290, 0x22f3, 0x32d2, 0x4235, 0x5214, 0x6277, 0x7256,
    0xb5ea, 0xa5cb, 0x95a8, 0x8589, 0xf56e, 0xe54f, 0xd52c, 0xc50d,
    0x34e2, 0x24c3, 0x14a0, 0x0481, 0x7466, 0x6447, 0x5424, 0x4405,
    0xa7db, 0xb7fa, 0x8799, 0x97b8, 0xe75f, 0xf77e, 0xc71d, 0xd73c,
    0x26d3, 0x36f2, 0x0691, 0x16b0, 0x6657, 0x7676, 0x4615, 0x5634,
    0xd94c, 0xc96d, 0xf90e, 0xe92f, 0x99c8, 0x89e9, 0xb98a, 0xa9ab,
    0x5844, 0x4865, 0x7806, 0x6827, 0x18c0, 0x08e1, 0x3882, 0x28a3,
    0xcb7d, 0xdb5c, 0xeb3f, 0xfb1e, 0x8bf9, 0x9bd8, 0xabbb, 0xbb9a,
    0x4a75, 0x5a54, 0x6a37, 0x7a16, 0x0af1, 0x1ad0, 0x2ab3, 0x3a92,
    0xfd2e, 0xed0f, 0xdd6c, 0xcd4d, 0xbdaa, 0xad8b, 0x9de8, 0x8dc9,
    0x7c26, 0x6c07, 0x5c64, 0x4c45, 0x3ca2, 0x2c83, 0x1ce0, 0x0cc1,
    0xef1f, 0xff3e, 0xcf5d, 0xdf7c, 0xaf9b, 0xbfba, 0x8fd9, 0x9ff8,
    0x6e17, 0x7e36, 0x4e55, 0x5e74, 0x2e93, 0x3eb2, 0x0ed1, 0x1ef0,
];

/// Compute raw 16-bit CRC-16/XMODEM checksum over a byte slice.
/// Output for `"123456789"` is `0x31C3`.
pub fn crc16(bytes: []const u8): u16 {
    let crc: u16 = 0;
    let i: usize = 0;
    while (i < bytes.len) : (i += 1) {
        const ch: u16 = bytes[i];
        const idx: usize = @intCast((ch ^ (crc >> 8)) & 0xFF);
        crc = LOOKUP[idx] ^ ((crc & 0xFF) << 8);
    }
    return crc;
}

/// Convert a UTF-16 code-unit slice into a newly allocated UTF-8 byte slice,
/// matching upstream `toUTF8Array` surrogate-pair encoding semantics.
pub fn toUTF8Array(allocator: std.mem.Allocator, units: []const u16): ![]u8 {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);
    let i: usize = 0;
    while (i < units.len) : (i += 1) {
        let code: u32 = units[i];
        if (code < 128) {
            try out.append(allocator, @intCast(code));
        } else if (code < 2048) {
            try out.append(allocator, @intCast((code >> 6) | 192));
            try out.append(allocator, @intCast((code & 63) | 128));
        } else if (
            ((code & 0xFC00) == 0xD800) &&
            (i + 1) < units.len &&
            ((units[i + 1] & 0xFC00) == 0xDC00)
        ) {
            i += 1;
            code = 0x10000 + ((code & 0x03FF) << 10) + (@as(u32, units[i]) & 0x03FF);
            try out.append(allocator, @intCast((code >> 18) | 240));
            try out.append(allocator, @intCast(((code >> 12) & 63) | 128));
            try out.append(allocator, @intCast(((code >> 6) & 63) | 128));
            try out.append(allocator, @intCast((code & 63) | 128));
        } else {
            try out.append(allocator, @intCast((code >> 12) | 224));
            try out.append(allocator, @intCast(((code >> 6) & 63) | 128));
            try out.append(allocator, @intCast((code & 63) | 128));
        }
    }
    return out.toOwnedSlice(allocator);
}

/// Extract the Redis Cluster `{hashtag}` slice from `key` if a non-empty
/// `{...}` tag exists; otherwise return `key` unchanged.
pub fn extractHashTag(key: []const u8): []const u8 {
    let i: usize = 0;
    let start: usize = 0;
    let found_open: bool = false;
    while (i < key.len) : (i += 1) {
        const ch = key[i];
        if (!found_open) {
            if (ch == 0x7B) {
                found_open = true;
                start = i + 1;
            }
        } else if (ch == 0x7D) {
            if (i != start) {
                return key[start..i];
            }
            return key;
        }
    }
    return key;
}

/// Convert a UTF-8 string or raw byte buffer into a Redis Cluster hash slot (`0..16383`).
/// Mirrors upstream `generate(str)` single-pass `{hashtag}` + CRC-16/XMODEM logic.
pub fn generate(key: []const u8): u16 {
    let i: usize = 0;
    let has_start: bool = false;
    let start: usize = 0;
    let result: u16 = 0;
    let result_hash: u16 = 0;

    while (i < key.len) {
        const ch: u16 = key[i];
        i += 1;
        if (!has_start) {
            if (ch == 0x7B) {
                has_start = true;
                start = i;
            }
        } else if (ch != 0x7D) {
            const hidx: usize = @intCast((ch ^ (result_hash >> 8)) & 0xFF);
            result_hash = LOOKUP[hidx] ^ ((result_hash & 0xFF) << 8);
        } else if (i - 1 != start) {
            return result_hash & SLOT_MASK;
        }

        const idx: usize = @intCast((ch ^ (result >> 8)) & 0xFF);
        result = LOOKUP[idx] ^ ((result & 0xFF) << 8);
    }

    return result & SLOT_MASK;
}

/// Alias for `generate`, matching upstream TypeScript declaration `calculate(value)`.
pub fn calculate(key: []const u8): u16 {
    return generate(key);
}

/// Convert an array of multiple keys into a Redis Cluster hash slot.
/// Returns `-1` if `keys` is empty or if any key maps to a different slot than the first.
pub fn generateMulti(keys: []const []const u8): i32 {
    if (keys.len == 0) {
        return -1;
    }
    const base: u16 = generate(keys[0]);
    let i: usize = 1;
    while (i < keys.len) : (i += 1) {
        if (generate(keys[i]) != base) {
            return -1;
        }
    }
    return @intCast(base);
}
