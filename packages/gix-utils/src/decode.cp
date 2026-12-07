// packages/gix-utils/src/decode.cp — Variable-length integer decoding (mirrors gix_utils::decode)

const std = @import("std");

pub enum Leb64ErrorKind {
    None,
    UnexpectedEof,
    Overflow,
}

/// Decoded Git-style LEB64 (offset encoding) value and number of bytes consumed.
pub struct Leb64Result {
    pub value: u64 = 0;
    pub bytes_read: usize = 0;
    pub err: Leb64ErrorKind = Leb64ErrorKind.None;

    pub fn isOk(): bool {
        return _.err == Leb64ErrorKind.None;
    }
}

/// Decode a Git-style variable-length integer (offset encoding) from `input`.
/// Mirrors `gix_utils::decode::leb64_from_read`.
pub fn leb64FromSlice(input: []const u8): Leb64Result {
    if (input.len == 0) {
        return Leb64Result { err: Leb64ErrorKind.UnexpectedEof };
    }
    let c: u8 = input[0];
    let i: usize = 1;
    let value: u64 = @as(u64, c & 0x7f);

    while ((c & 0x80) != 0) {
        if (i >= input.len) {
            return Leb64Result { bytes_read: i, err: Leb64ErrorKind.UnexpectedEof };
        }
        c = input[i];
        i += 1;

        const add1 = @addWithOverflow(value, @as(u64, 1));
        if (add1[1] != 0) {
            return Leb64Result { bytes_read: i, err: Leb64ErrorKind.Overflow };
        }
        if ((add1[0] >> 57) != 0) {
            return Leb64Result { bytes_read: i, err: Leb64ErrorKind.Overflow };
        }
        const shifted: u64 = add1[0] << 7;
        const add2 = @addWithOverflow(shifted, @as(u64, c & 0x7f));
        if (add2[1] != 0) {
            return Leb64Result { bytes_read: i, err: Leb64ErrorKind.Overflow };
        }
        value = add2[0];
    }

    return Leb64Result { value: value, bytes_read: i, err: Leb64ErrorKind.None };
}
