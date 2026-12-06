// packages/hex-conservative/src/table.cp
// 1:1 port of hex-conservative 1.3.0 `Case`, `Char`, and `Table` from `src/lib.rs`

/// Possible case of hex encoding.
pub enum Case {
    /// Produce lower-case chars (`[0-9a-f]`). This is the default.
    Lower,
    /// Produce upper-case chars (`[0-9A-F]`).
    Upper,
}

/// Returns the default `Case` (`Case.Lower`).
pub fn defaultCase(): Case {
    return Case.Lower;
}

/// A valid hex character: one of `[0-9a-fA-F]`.
///
/// Underlying byte value matches the ASCII byte value of the character.
pub struct HexChar {
    /// Raw ASCII byte value guaranteed to be one of `[0-9a-fA-F]`.
    pub byte: u8,

    pub const ZERO: u8 = '0';
    pub const ONE: u8 = '1';
    pub const TWO: u8 = '2';
    pub const THREE: u8 = '3';
    pub const FOUR: u8 = '4';
    pub const FIVE: u8 = '5';
    pub const SIX: u8 = '6';
    pub const SEVEN: u8 = '7';
    pub const EIGHT: u8 = '8';
    pub const NINE: u8 = '9';
    pub const LOWER_A: u8 = 'a';
    pub const LOWER_B: u8 = 'b';
    pub const LOWER_C: u8 = 'c';
    pub const LOWER_D: u8 = 'd';
    pub const LOWER_E: u8 = 'e';
    pub const LOWER_F: u8 = 'f';
    pub const UPPER_A: u8 = 'A';
    pub const UPPER_B: u8 = 'B';
    pub const UPPER_C: u8 = 'C';
    pub const UPPER_D: u8 = 'D';
    pub const UPPER_E: u8 = 'E';
    pub const UPPER_F: u8 = 'F';

    /// Constructs a `HexChar` from a byte if it is a valid ASCII hex digit, or `null` otherwise.
    pub static fn fromByte(b: u8): HexChar? {
        if (decodeNibble(b) != null) {
            return HexChar { byte: b };
        }
        return null;
    }

    /// Constructs a `HexChar` from a known-valid ASCII hex byte.
    pub static fn fromByteUnchecked(b: u8): HexChar {
        return HexChar { byte: b };
    }

    /// Returns the nibble value (0–15) of an ASCII hex byte, or `null` if invalid.
    pub static fn decodeNibble(b: u8): u8? {
        if (b >= '0' && b <= '9') return b - '0';
        if (b >= 'a' && b <= 'f') return b - 'a' + 10;
        if (b >= 'A' && b <= 'F') return b - 'A' + 10;
        return null;
    }

    /// Returns the nibble value (0–15) of this `HexChar`.
    pub fn nibble(): u8 {
        return HexChar.decodeNibble(_.byte) ?? 0;
    }

    /// Converts this `HexChar` to its ASCII byte `u8`.
    pub fn toByte(): u8 {
        return _.byte;
    }

    /// Formats debug representation with single quotes (e.g. `'a'`).
    pub fn toDebugBuf(): [3]u8 {
        return [ '\'', _.byte, '\'' ];
    }

    /// Equality comparison.
    pub fn eq(other: HexChar): bool {
        return _.byte == other.byte;
    }

    /// Ordering comparison.
    pub fn cmp(other: HexChar): i8 {
        if (_.byte < other.byte) return -1;
        if (_.byte > other.byte) return 1;
        return 0;
    }
}

/// Alias matching Rust `hex_conservative::Char`.
pub type Char = HexChar;

/// Lowercase 16-entry hex lookup table.
pub const LOWER_TABLE_BYTES: [16]u8 = [
    '0', '1', '2', '3', '4', '5', '6', '7',
    '8', '9', 'a', 'b', 'c', 'd', 'e', 'f',
];

/// Uppercase 16-entry hex lookup table.
pub const UPPER_TABLE_BYTES: [16]u8 = [
    '0', '1', '2', '3', '4', '5', '6', '7',
    '8', '9', 'A', 'B', 'C', 'D', 'E', 'F',
];

/// Lookup table of 16 ASCII hex characters.
pub struct Table {
    pub chars: [16]u8,

    /// Lowercase hex table (`0-9a-f`).
    pub static fn lower(): Table {
        return Table { chars: LOWER_TABLE_BYTES };
    }

    /// Uppercase hex table (`0-9A-F`).
    pub static fn upper(): Table {
        return Table { chars: UPPER_TABLE_BYTES };
    }

    /// Returns the encoding table for the given `Case`.
    pub static fn forCase(c: Case): Table {
        if (c == Case.Upper) return Table.upper();
        return Table.lower();
    }

    /// Encodes a single byte as two ASCII bytes `[high, low]`.
    pub fn byteToBytes(byte: u8): [2]u8 {
        const hi = _.chars[@as(usize, @intCast(byte >> 4))];
        const lo = _.chars[@as(usize, @intCast(byte & 0x0F))];
        return [ hi, lo ];
    }

    /// Writes the single byte as two ASCII chars into `dest` and returns a slice to `dest`.
    pub fn byteToStr(dest: *[2]u8, byte: u8): []const u8 {
        dest[0] = _.chars[@as(usize, @intCast(byte >> 4))];
        dest[1] = _.chars[@as(usize, @intCast(byte & 0x0F))];
        return dest[0..2];
    }

    /// Encodes a single byte as two `HexChar` values `[high, low]`.
    pub fn byteToHexChars(byte: u8): [2]HexChar {
        const hi = HexChar.fromByteUnchecked(_.chars[@as(usize, @intCast(byte >> 4))]);
        const lo = HexChar.fromByteUnchecked(_.chars[@as(usize, @intCast(byte & 0x0F))]);
        return [ hi, lo ];
    }

    /// Table equality (distinguishes LOWER vs UPPER via index 10).
    pub fn eq(other: Table): bool {
        return _.chars[10] == other.chars[10];
    }
}

/// Returns the encoding table for a `Case`.
pub fn caseTable(c: Case): Table {
    return Table.forCase(c);
}
