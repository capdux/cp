// faster-hex/src/tables.cp — Case policy enum and 256-entry hex encode/decode lookup tables.
// Ported 1:1 from crates.io/faster-hex@2.1.0 `src/encode.rs` and `src/decode.rs`.

/// Sentinel value marking an invalid ASCII hex byte in `UNHEX*` lookup tables (`u8::MAX`).
pub const NIL: u8 = 0xFF;

/// Lowercase ASCII hex digit alphabet (`0123456789abcdef`).
pub const TABLE_LOWER: [16]u8 = [
    '0', '1', '2', '3', '4', '5', '6', '7', '8', '9', 'a', 'b', 'c', 'd', 'e', 'f',
];

/// Uppercase ASCII hex digit alphabet (`0123456789ABCDEF`).
pub const TABLE_UPPER: [16]u8 = [
    '0', '1', '2', '3', '4', '5', '6', '7', '8', '9', 'A', 'B', 'C', 'D', 'E', 'F',
];

/// Which ASCII letter cases are accepted when checking or decoding hex (`faster_hex::CheckCase`).
///
/// `None` is the default and accepts mixed case; it does not disable character validation.
/// All policies accept ASCII digits `'0'..'9'` and reject prefixes, whitespace, and non-ASCII bytes.
pub enum CheckCase {
    /// Accept uppercase and lowercase, including a mixture of both.
    None,
    /// Accept digits and lowercase `'a'..'f'` only.
    Lower,
    /// Accept digits and uppercase `'A'..'F'` only.
    Upper,
}

/// Builds a 256-entry ASCII-to-nibble lookup table for the given `CheckCase` policy.
pub fn initUnhexArray(check_case: CheckCase): [256]u8 {
    @setEvalBranchQuota(10000);
    let arr: [256]u8 = std.mem.zeroes([256]u8);
    let i: usize = 0;
    while (i < 256) {
        const b: u8 = @as(u8, @truncate(i));
        if (b >= '0' && b <= '9') {
            arr[i] = b - '0';
        } else if (b >= 'a' && b <= 'f') {
            arr[i] = if (check_case == CheckCase.Lower || check_case == CheckCase.None)
                b - 'a' + 10
            else
                NIL;
        } else if (b >= 'A' && b <= 'F') {
            arr[i] = if (check_case == CheckCase.Upper || check_case == CheckCase.None)
                b - 'A' + 10
            else
                NIL;
        } else {
            arr[i] = NIL;
        }
        i += 1;
    }
    return arr;
}

/// Builds a 256-entry ASCII-to-high-nibble (`nibble << 4`) lookup table.
pub fn initUnhex4Array(check_case: CheckCase): [256]u8 {
    @setEvalBranchQuota(10000);
    const unhex = initUnhexArray(check_case);
    let arr: [256]u8 = std.mem.zeroes([256]u8);
    let i: usize = 0;
    while (i < 256) {
        if (unhex[i] != NIL) {
            arr[i] = unhex[i] << 4;
        } else {
            arr[i] = NIL;
        }
        i += 1;
    }
    return arr;
}

/// Builds a 256-entry byte-to-two-ASCII-hex-chars pair table.
pub fn initEncodePairs(alphabet: [16]u8): [256][2]u8 {
    @setEvalBranchQuota(10000);
    let pairs: [256][2]u8 = std.mem.zeroes([256][2]u8);
    let i: usize = 0;
    while (i < 256) {
        pairs[i][0] = alphabet[i >> 4];
        pairs[i][1] = alphabet[i & 15];
        i += 1;
    }
    return pairs;
}

/// 256-entry ASCII-to-nibble table accepting mixed case (`0-9`, `a-f`, `A-F`).
pub const UNHEX: [256]u8 = initUnhexArray(CheckCase.None);

/// 256-entry ASCII-to-nibble table accepting lowercase only (`0-9`, `a-f`).
pub const UNHEX_LOWER: [256]u8 = initUnhexArray(CheckCase.Lower);

/// 256-entry ASCII-to-nibble table accepting uppercase only (`0-9`, `A-F`).
pub const UNHEX_UPPER: [256]u8 = initUnhexArray(CheckCase.Upper);

/// 256-entry ASCII-to-shifted-high-nibble (`nibble << 4`) table accepting mixed case.
pub const UNHEX4: [256]u8 = initUnhex4Array(CheckCase.None);

/// 256-entry ASCII-to-shifted-high-nibble table accepting lowercase only.
pub const UNHEX4_LOWER: [256]u8 = initUnhex4Array(CheckCase.Lower);

/// 256-entry ASCII-to-shifted-high-nibble table accepting uppercase only.
pub const UNHEX4_UPPER: [256]u8 = initUnhex4Array(CheckCase.Upper);

/// 256-entry byte-to-lowercase-ASCII-pair lookup table (`PAIRS_LOWER`).
pub const PAIRS_LOWER: [256][2]u8 = initEncodePairs(TABLE_LOWER);

/// 256-entry byte-to-uppercase-ASCII-pair lookup table (`PAIRS_UPPER`).
pub const PAIRS_UPPER: [256][2]u8 = initEncodePairs(TABLE_UPPER);

/// Returns a pointer to the `UNHEX` table corresponding to `check_case`.
pub fn unhexTableForCase(check_case: CheckCase): *const [256]u8 {
    return switch (check_case) {
        .None => &UNHEX,
        .Lower => &UNHEX_LOWER,
        .Upper => &UNHEX_UPPER,
    };
}

/// Returns a pointer to the `UNHEX4` table corresponding to `check_case`.
pub fn unhex4TableForCase(check_case: CheckCase): *const [256]u8 {
    return switch (check_case) {
        .None => &UNHEX4,
        .Lower => &UNHEX4_LOWER,
        .Upper => &UNHEX4_UPPER,
    };
}

/// Returns a pointer to `PAIRS_UPPER` if `upper_case` is true, otherwise `PAIRS_LOWER`.
pub fn pairsTableForCase(upper_case: bool): *const [256][2]u8 {
    return if (upper_case) &PAIRS_UPPER else &PAIRS_LOWER;
}

/// Returns `true` if byte `b` is a valid ASCII hex digit under `check_case`.
pub fn isHexByte(b: u8, check_case: CheckCase): bool {
    const tbl = unhexTableForCase(check_case);
    return tbl[@as(usize, @intCast(b))] != NIL;
}

/// Decodes a single ASCII hex digit under `check_case`, returning `null` if invalid.
pub fn decodeNibble(b: u8, check_case: CheckCase): u8? {
    const tbl = unhexTableForCase(check_case);
    const v = tbl[@as(usize, @intCast(b))];
    if (v == NIL) {
        return null;
    }
    return v;
}

/// Encodes a single 4-bit nibble (`0..15`) into an ASCII hex byte.
pub fn encodeNibble(nibble: u8, upper_case: bool): u8 {
    const idx: usize = @as(usize, @intCast(nibble & 0x0F));
    return if (upper_case) TABLE_UPPER[idx] else TABLE_LOWER[idx];
}
