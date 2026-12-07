// Exact BurntSushi FST v3 common input byte frequency tables (mirroring fst/src/raw/common_inputs.rs).
const std = @import("std");

/// Maps a byte value `b` to its 1-based popularity rank (0 = not in top 255).
/// Used to pack frequent ASCII transition bytes into 6 bits of a single-transition node header.
pub const COMMON_INPUTS: [256]u8 = [
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    63, 0, 0, 0, 0, 0, 0, 45, 0, 0, 0, 0, 0, 34, 49, 0,
    38, 35, 36, 40, 42, 41, 44, 43, 46, 47, 0, 0, 0, 0, 0, 0,
    0, 32, 48, 33, 39, 50, 51, 52, 53, 54, 55, 56, 37, 29, 57, 58,
    31, 0, 59, 28, 30, 60, 61, 62, 0, 0, 0, 0, 0, 0, 0, 27,
    0, 1, 18, 12, 13, 2, 20, 15, 16, 4, 24, 21, 9, 14, 6, 5,
    17, 25, 3, 7, 8, 11, 22, 19, 23, 10, 26, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
];

/// Inverse table: maps a 1-based common input index `idx` back to its byte value.
pub const COMMON_INPUTS_INV: [256]u8 = [
    0, 'a', 'e', 'r', 'i', 'o', 'n', 's', 't', 'l', 'y', 'u', 'c', 'd', 'm', 'g',
    'h', 'p', 'b', 'w', 'f', 'k', 'v', 'x', 'j', 'q', 'z', '_', 'S', 'M', 'T', 'P',
    'A', 'C', '-', '1', '2', 'L', '0', 'D', '3', '5', '4', '7', '6', '\'', '8', '9',
    'B', '.', 'E', 'F', 'G', 'H', 'I', 'J', 'K', 'N', 'O', 'R', 'U', 'V', 'W', ' ',
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
];

/// Returns the common input index for `input` if it fits within `max`, otherwise 0.
pub fn commonIdx(input: u8, max: u8): u8 {
    const val = COMMON_INPUTS[@as(usize, input)];
    if (val > max) return 0;
    return val;
}

/// Returns the byte corresponding to common input index `idx`, or null if `idx == 0`.
pub fn commonInput(idx: u8): u8? {
    if (idx == 0) return null;
    return COMMON_INPUTS_INV[@as(usize, idx)];
}
