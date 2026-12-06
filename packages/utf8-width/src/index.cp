// Source: crates.io/utf8-width@0.1.9 (https://github.com/magiclen/utf8-width, MIT) | Upstream LOC: 94 -> CP LOC: 109 (116.0%)
//
// # UTF-8 Width
//
// To determine the width of a UTF-8 character by providing its first byte.
//
// References: <https://tools.ietf.org/html/rfc3629>
//
// ## Examples
//
// ```cp
// import { getWidth } from "utf8-width";
// const w1 = getWidth('1'); // 1
// const s = "中";
// const w3 = getWidth(s[0]); // 3
// ```

/// Minimum byte of the first invalid UTF-8 leading byte range (`0x80..=0xC1`).
/// Covers continuation bytes (`0x80..=0xBF`) and overlong 2-byte prefixes (`0xC0..=0xC1`).
pub const MIN_0_1: u8 = 0x80;
/// Maximum byte of the first invalid UTF-8 leading byte range (`0x80..=0xC1`).
pub const MAX_0_1: u8 = 0xC1;

/// Minimum byte of the second invalid UTF-8 leading byte range (`0xF5..=0xFF`).
/// Covers code points above U+10FFFF and invalid prefixes (`0xF5..=0xFF`).
pub const MIN_0_2: u8 = 0xF5;
/// Maximum byte of the second invalid UTF-8 leading byte range (`0xF5..=0xFF`).
pub const MAX_0_2: u8 = 0xFF;

/// Minimum byte for 1-byte (ASCII) UTF-8 characters (`0x00..=0x7F`).
pub const MIN_1: u8 = 0x00;
/// Maximum byte for 1-byte (ASCII) UTF-8 characters (`0x00..=0x7F`).
pub const MAX_1: u8 = 0x7F;

/// Minimum leading byte for 2-byte UTF-8 characters (`0xC2..=0xDF`).
pub const MIN_2: u8 = 0xC2;
/// Maximum leading byte for 2-byte UTF-8 characters (`0xC2..=0xDF`).
pub const MAX_2: u8 = 0xDF;

/// Minimum leading byte for 3-byte UTF-8 characters (`0xE0..=0xEF`).
pub const MIN_3: u8 = 0xE0;
/// Maximum leading byte for 3-byte UTF-8 characters (`0xE0..=0xEF`).
pub const MAX_3: u8 = 0xEF;

/// Minimum leading byte for 4-byte UTF-8 characters (`0xF0..=0xF4`).
pub const MIN_4: u8 = 0xF0;
/// Maximum leading byte for 4-byte UTF-8 characters (`0xF0..=0xF4`).
pub const MAX_4: u8 = 0xF4;

/// Returns `true` if `byte` is a valid 1-byte (ASCII) UTF-8 leading byte (`0x00..=0x7F`).
pub fn isWidth1(byte: u8): bool {
    return byte <= MAX_1; // no need to check `MIN_1 <= byte`
}

/// Returns `true` if `byte` is a valid 2-byte UTF-8 leading byte (`0xC2..=0xDF`).
pub fn isWidth2(byte: u8): bool {
    return byte >= MIN_2 && byte <= MAX_2;
}

/// Returns `true` if `byte` is a valid 3-byte UTF-8 leading byte (`0xE0..=0xEF`).
pub fn isWidth3(byte: u8): bool {
    return byte >= MIN_3 && byte <= MAX_3;
}

/// Returns `true` if `byte` is a valid 4-byte UTF-8 leading byte (`0xF0..=0xF4`).
pub fn isWidth4(byte: u8): bool {
    return byte >= MIN_4 && byte <= MAX_4;
}

/// Returns `true` if `byte` is an invalid UTF-8 leading byte (`0x80..=0xC1` or `0xF5..=0xFF`).
pub fn isWidth0(byte: u8): bool {
    return (byte >= MIN_0_1 && byte <= MAX_0_1) || MIN_0_2 <= byte; // no need to check `byte <= MAX_0_2`
}

/// Given a first byte, determine how many bytes are in this UTF-8 character.
/// If the UTF-8 character is invalid, return `0`; otherwise, return `1` to `4`.
pub fn getWidth(byte: u8): usize {
    if (isWidth1(byte)) {
        return 1;
    } else if (isWidth2(byte)) {
        return 2;
    } else if (isWidth3(byte)) {
        return 3;
    } else if (isWidth4(byte)) {
        return 4;
    } else {
        return 0;
    }
}

/// *Assuming the input first byte is from a valid UTF-8 character*, determine how many
/// bytes are in this UTF-8 character. It returns `1` to `4`.
///
/// # Safety
///
/// You must ensure that the input byte is a valid UTF-8 first byte on your own.
/// Passing an invalid leading byte (`0x80..=0xC1` or `0xF5..=0xFF`) produces an
/// unspecified width between `2` and `4` rather than `0`.
pub fn getWidthAssumeValid(byte: u8): usize {
    if (byte <= MAX_1) {
        return 1;
    } else if (byte <= MAX_2) {
        return 2;
    } else if (byte <= MAX_3) {
        return 3;
    } else {
        return 4;
    }
}
