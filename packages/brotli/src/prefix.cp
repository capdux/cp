// Prefix code range tables matching brotli.js `dec/prefix.js` (RFC 7932 Section 5).

pub struct PrefixCodeRange {
    offset: u32,
    nbits: u8,
}

pub fn prefixCodeRange(offset: u32, nbits: u8): PrefixCodeRange {
    return PrefixCodeRange{ .offset = offset, .nbits = nbits };
}

pub const kBlockLengthPrefixCode: [26]PrefixCodeRange = [
    PrefixCodeRange{ .offset = 1, .nbits = 2 },
    PrefixCodeRange{ .offset = 5, .nbits = 2 },
    PrefixCodeRange{ .offset = 9, .nbits = 2 },
    PrefixCodeRange{ .offset = 13, .nbits = 2 },
    PrefixCodeRange{ .offset = 17, .nbits = 3 },
    PrefixCodeRange{ .offset = 25, .nbits = 3 },
    PrefixCodeRange{ .offset = 33, .nbits = 3 },
    PrefixCodeRange{ .offset = 41, .nbits = 3 },
    PrefixCodeRange{ .offset = 49, .nbits = 4 },
    PrefixCodeRange{ .offset = 65, .nbits = 4 },
    PrefixCodeRange{ .offset = 81, .nbits = 4 },
    PrefixCodeRange{ .offset = 97, .nbits = 4 },
    PrefixCodeRange{ .offset = 113, .nbits = 5 },
    PrefixCodeRange{ .offset = 145, .nbits = 5 },
    PrefixCodeRange{ .offset = 177, .nbits = 5 },
    PrefixCodeRange{ .offset = 209, .nbits = 5 },
    PrefixCodeRange{ .offset = 241, .nbits = 6 },
    PrefixCodeRange{ .offset = 305, .nbits = 6 },
    PrefixCodeRange{ .offset = 369, .nbits = 7 },
    PrefixCodeRange{ .offset = 497, .nbits = 8 },
    PrefixCodeRange{ .offset = 753, .nbits = 9 },
    PrefixCodeRange{ .offset = 1265, .nbits = 10 },
    PrefixCodeRange{ .offset = 2289, .nbits = 11 },
    PrefixCodeRange{ .offset = 4337, .nbits = 12 },
    PrefixCodeRange{ .offset = 8433, .nbits = 13 },
    PrefixCodeRange{ .offset = 16625, .nbits = 24 },
];

pub const kInsertLengthPrefixCode: [24]PrefixCodeRange = [
    PrefixCodeRange{ .offset = 0, .nbits = 0 },
    PrefixCodeRange{ .offset = 1, .nbits = 0 },
    PrefixCodeRange{ .offset = 2, .nbits = 0 },
    PrefixCodeRange{ .offset = 3, .nbits = 0 },
    PrefixCodeRange{ .offset = 4, .nbits = 0 },
    PrefixCodeRange{ .offset = 5, .nbits = 0 },
    PrefixCodeRange{ .offset = 6, .nbits = 1 },
    PrefixCodeRange{ .offset = 8, .nbits = 1 },
    PrefixCodeRange{ .offset = 10, .nbits = 2 },
    PrefixCodeRange{ .offset = 14, .nbits = 2 },
    PrefixCodeRange{ .offset = 18, .nbits = 3 },
    PrefixCodeRange{ .offset = 26, .nbits = 3 },
    PrefixCodeRange{ .offset = 34, .nbits = 4 },
    PrefixCodeRange{ .offset = 50, .nbits = 4 },
    PrefixCodeRange{ .offset = 66, .nbits = 5 },
    PrefixCodeRange{ .offset = 98, .nbits = 5 },
    PrefixCodeRange{ .offset = 130, .nbits = 6 },
    PrefixCodeRange{ .offset = 194, .nbits = 7 },
    PrefixCodeRange{ .offset = 322, .nbits = 8 },
    PrefixCodeRange{ .offset = 578, .nbits = 9 },
    PrefixCodeRange{ .offset = 1090, .nbits = 10 },
    PrefixCodeRange{ .offset = 2114, .nbits = 12 },
    PrefixCodeRange{ .offset = 6210, .nbits = 14 },
    PrefixCodeRange{ .offset = 22594, .nbits = 24 },
];

pub const kCopyLengthPrefixCode: [24]PrefixCodeRange = [
    PrefixCodeRange{ .offset = 2, .nbits = 0 },
    PrefixCodeRange{ .offset = 3, .nbits = 0 },
    PrefixCodeRange{ .offset = 4, .nbits = 0 },
    PrefixCodeRange{ .offset = 5, .nbits = 0 },
    PrefixCodeRange{ .offset = 6, .nbits = 0 },
    PrefixCodeRange{ .offset = 7, .nbits = 0 },
    PrefixCodeRange{ .offset = 8, .nbits = 0 },
    PrefixCodeRange{ .offset = 9, .nbits = 0 },
    PrefixCodeRange{ .offset = 10, .nbits = 1 },
    PrefixCodeRange{ .offset = 12, .nbits = 1 },
    PrefixCodeRange{ .offset = 14, .nbits = 2 },
    PrefixCodeRange{ .offset = 18, .nbits = 2 },
    PrefixCodeRange{ .offset = 22, .nbits = 3 },
    PrefixCodeRange{ .offset = 30, .nbits = 3 },
    PrefixCodeRange{ .offset = 38, .nbits = 4 },
    PrefixCodeRange{ .offset = 54, .nbits = 4 },
    PrefixCodeRange{ .offset = 70, .nbits = 5 },
    PrefixCodeRange{ .offset = 102, .nbits = 5 },
    PrefixCodeRange{ .offset = 134, .nbits = 6 },
    PrefixCodeRange{ .offset = 198, .nbits = 7 },
    PrefixCodeRange{ .offset = 326, .nbits = 8 },
    PrefixCodeRange{ .offset = 582, .nbits = 9 },
    PrefixCodeRange{ .offset = 1094, .nbits = 10 },
    PrefixCodeRange{ .offset = 2118, .nbits = 24 },
];

pub const kInsertRangeLut: [9]u8 = [0, 0, 8, 8, 0, 16, 8, 16, 16];
pub const kCopyRangeLut: [9]u8 = [0, 8, 0, 8, 16, 0, 16, 8, 16];
