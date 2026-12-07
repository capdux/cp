// Digit character sets for SeparatorPolicy (crates.io/thousands/src/digits.rs).

/// The decimal digits, in ASCII (`'0'..'9'`).
pub const ASCII_DECIMAL: [10]u32 = [
    '0', '1', '2', '3', '4', '5', '6', '7', '8', '9',
];

/// The hexadecimal digits, in ASCII (`'0'..'9'`, `'a'..'f'`, `'A'..'F'`).
pub const ASCII_HEXADECIMAL: [22]u32 = [
    '0', '1', '2', '3', '4', '5', '6', '7', '8', '9',
    'a', 'b', 'c', 'd', 'e', 'f', 'A', 'B', 'C', 'D', 'E', 'F',
];

/// Returns true if `cp` is contained in the `digits` slice.
pub fn containsDigit(digits: []const u32, cp: u32): bool {
    for (i of 0..digits.len) {
        if (digits[i] == cp) {
            return true;
        }
    }
    return false;
}
