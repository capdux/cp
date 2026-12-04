// Source: crates.io/base64 (https://github.com/marshallpierce/rust-base64)
// Module: alphabet.cp — Base64 Alphabet abstraction, validation, lookup tables, and RFC/standard presets.

const std = @import("std");

const FEATURE_STD: bool = true;
const FEATURE_ALLOC: bool = true;

/// Number of symbols in a Base64 alphabet (2^6 = 64).
pub const ALPHABET_SIZE: usize = 64;

/// The ASCII padding byte `'='` (0x3D) used in padded Base64 encodings.
pub const PAD_BYTE: u8 = '=';

/// Sentinel value placed in 256-byte decode lookup tables for invalid bytes.
pub const INVALID_VALUE: u8 = 255;

/// Possible error kinds when constructing an `Alphabet` from a string or byte slice.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum ParseAlphabetErrorKind {
    /// Alphabets must be exactly 64 ASCII bytes long.
    InvalidLength,
    /// All 64 bytes in an alphabet must be unique; a duplicate byte was encountered.
    DuplicatedByte,
    /// All bytes must be printable ASCII in the inclusive range `[32, 126]`.
    UnprintableByte,
    /// The padding byte `'='` (0x3D) is reserved and cannot appear in an alphabet.
    ReservedByte,
}

/// Detailed error value returned when validating or constructing a custom `Alphabet`.
///
/// Carries both the error `kind` and the offending `byte` (when applicable).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ParseAlphabetError {
    /// Classification of the alphabet validation failure.
    pub kind: ParseAlphabetErrorKind,
    /// Offending byte value (0 for `InvalidLength`).
    pub byte: u8,
    /// Zero-based index where the error was first detected.
    pub index: usize,

    /// Construct an `InvalidLength` error.
    pub static fn invalidLength(actual_len: usize): ParseAlphabetError {
        return ParseAlphabetError {
            kind: ParseAlphabetErrorKind.InvalidLength,
            byte: 0,
            index: actual_len,
        };
    }

    /// Construct a `DuplicatedByte` error for `byte` at `index`.
    pub static fn duplicatedByte(byte: u8, index: usize): ParseAlphabetError {
        return ParseAlphabetError {
            kind: ParseAlphabetErrorKind.DuplicatedByte,
            byte: byte,
            index: index,
        };
    }

    /// Construct an `UnprintableByte` error for `byte` at `index`.
    pub static fn unprintableByte(byte: u8, index: usize): ParseAlphabetError {
        return ParseAlphabetError {
            kind: ParseAlphabetErrorKind.UnprintableByte,
            byte: byte,
            index: index,
        };
    }

    /// Construct a `ReservedByte` error for `byte` at `index`.
    pub static fn reservedByte(byte: u8, index: usize): ParseAlphabetError {
        return ParseAlphabetError {
            kind: ParseAlphabetErrorKind.ReservedByte,
            byte: byte,
            index: index,
        };
    }

    /// Returns a human-readable diagnostic description of this error.
    pub fn message(): []const u8 {
        switch (_.kind) {
            .InvalidLength => return "Invalid length - must be 64 bytes",
            .DuplicatedByte => return "Duplicated byte in base64 alphabet",
            .UnprintableByte => return "Unprintable byte in base64 alphabet (must be in 32..=126)",
            .ReservedByte => return "Reserved byte '=' cannot be used in base64 alphabet",
        }
    }

    /// Formats a detailed diagnostic message into `dst` and returns the written slice.
    pub fn formatInto(dst: []u8): []const u8 {
        let written = std.fmt.bufPrint(dst, "{s} (byte=0x{x:0>2}, index={d})", .{
            _.message(),
            _.byte,
            _.index,
        }) catch {
            return _.message();
        };
        return written;
    }
}

/// Error set for fallible `Alphabet` construction routines.
pub err AlphabetErr {
    /// Alphabet length is not 64 bytes.
    InvalidLength,
    /// Alphabet contains at least one duplicated byte.
    DuplicatedByte,
    /// Alphabet contains a byte outside printable ASCII `[32, 126]`.
    UnprintableByte,
    /// Alphabet contains the reserved padding byte `'='`.
    ReservedByte,
}

/// Result wrapper returning either a validated `Alphabet` or a rich `ParseAlphabetError`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct AlphabetParseResult {
    /// Whether parsing succeeded.
    pub ok: bool,
    /// Parsed alphabet (valid only when `ok == true`).
    pub alphabet: Alphabet,
    /// Detailed error info (valid only when `ok == false`).
    pub error_info: ParseAlphabetError,

    /// Returns `true` if parsing succeeded.
    pub fn isOk(): bool {
        return _.ok;
    }

    /// Returns `true` if parsing failed.
    pub fn isErr(): bool {
        return !_.ok;
    }

    /// Converts this structured result into a CP error union.
    pub fn toResult(): AlphabetErr!Alphabet {
        if (_.ok) {
            return _.alphabet;
        }
        switch (_.error_info.kind) {
            .InvalidLength => return err.InvalidLength,
            .DuplicatedByte => return err.DuplicatedByte,
            .UnprintableByte => return err.UnprintableByte,
            .ReservedByte => return err.ReservedByte,
        }
    }
}

/// An alphabet defines the 64 ASCII characters (symbols) used for Base64 encoding and decoding.
///
/// Common alphabets are provided as constants (`ALPHABET_STANDARD`, `ALPHABET_URL_SAFE`,
/// `ALPHABET_CRYPT`, `ALPHABET_BCRYPT`, `ALPHABET_IMAP_MUTF7`, `ALPHABET_BIN_HEX`), and
/// custom alphabets can be constructed via `Alphabet.new` or `Alphabet.tryFrom`.
///
/// Every symbol in an `Alphabet` is guaranteed to be:
/// - Printable ASCII in `[32, 126]` (excluding DEL 127 and all control/non-ASCII bytes),
/// - Distinct from all other 63 symbols,
/// - Distinct from the padding byte `'='` (0x3D).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Alphabet {
    /// The 64 printable ASCII symbols indexed by their 6-bit Base64 value (`0..63`).
    pub symbols: [64]u8,

    /// Performs no validation checks so it can be evaluated at compile time for known-valid presets.
    pub static fn fromStrUnchecked(alphabet: []const u8): Alphabet {
        let syms: [64]u8 = [0; 64];
        let idx: usize = 0;
        while (idx < ALPHABET_SIZE && idx < alphabet.len) {
            syms[idx] = alphabet[idx];
            idx += 1;
        }
        return Alphabet { symbols: syms };
    }

    /// Validate and construct an `Alphabet` from a 64-byte slice, returning a rich `AlphabetParseResult`.
    pub static fn parse(alphabet: []const u8): AlphabetParseResult {
        if (alphabet.len != ALPHABET_SIZE) {
            return AlphabetParseResult {
                ok: false,
                alphabet: Alphabet { symbols: [0; 64] },
                error_info: ParseAlphabetError.invalidLength(alphabet.len),
            };
        }

        let idx: usize = 0;
        while (idx < ALPHABET_SIZE) {
            let byte = alphabet[idx];
            // Must be printable ASCII in [32, 126]; 127 (DEL) is rejected.
            if (byte < 32 || byte > 126) {
                return AlphabetParseResult {
                    ok: false,
                    alphabet: Alphabet { symbols: [0; 64] },
                    error_info: ParseAlphabetError.unprintableByte(byte, idx),
                };
            }
            // '=' is reserved for padding and cannot be used as an alphabet symbol.
            if (byte == PAD_BYTE) {
                return AlphabetParseResult {
                    ok: false,
                    alphabet: Alphabet { symbols: [0; 64] },
                    error_info: ParseAlphabetError.reservedByte(byte, idx),
                };
            }
            let probe: usize = 0;
            while (probe < ALPHABET_SIZE) {
                if (probe != idx && alphabet[probe] == byte) {
                    return AlphabetParseResult {
                        ok: false,
                        alphabet: Alphabet { symbols: [0; 64] },
                        error_info: ParseAlphabetError.duplicatedByte(byte, idx),
                    };
                }
                probe += 1;
            }
            idx += 1;
        }

        return AlphabetParseResult {
            ok: true,
            alphabet: Alphabet.fromStrUnchecked(alphabet),
            error_info: ParseAlphabetError.invalidLength(0),
        };
    }

    /// Create an `Alphabet` from a string of 64 unique printable ASCII bytes.
    ///
    /// Returns an `AlphabetErr` if the length is not 64, if any byte is unprintable,
    /// if `'='` is present, or if any byte is duplicated.
    pub static fn new(alphabet: []const u8): AlphabetErr!Alphabet {
        let res = Alphabet.parse(alphabet);
        return res.toResult();
    }

    /// Alias for `Alphabet.new` mirroring Rust's `TryFrom<&str> for Alphabet`.
    pub static fn tryFrom(alphabet: []const u8): AlphabetErr!Alphabet {
        return Alphabet.new(alphabet);
    }

    /// Returns a read-only slice view of the 64 ASCII symbols in this alphabet.
    pub fn asStr(): []const u8 {
        return _.symbols[0..ALPHABET_SIZE];
    }

    /// Returns a read-only byte slice of the 64 symbols.
    pub fn asBytes(): []const u8 {
        return _.symbols[0..ALPHABET_SIZE];
    }

    /// Returns the symbol at 6-bit index `six_bit` (masked to `0..63`).
    pub fn symbolAt(six_bit: u8): u8 {
        return _.symbols[(six_bit & 0x3F) as usize];
    }

    /// Returns `true` if `byte` is a member of this alphabet.
    pub fn containsByte(byte: u8): bool {
        let i: usize = 0;
        while (i < ALPHABET_SIZE) {
            if (_.symbols[i] == byte) {
                return true;
            }
            i += 1;
        }
        return false;
    }

    /// Returns the 6-bit index (`0..63`) for `byte`, or `null` if not in this alphabet.
    pub fn indexOf(byte: u8): u8? {
        let i: usize = 0;
        while (i < ALPHABET_SIZE) {
            if (_.symbols[i] == byte) {
                return i as u8;
            }
            i += 1;
        }
        return null;
    }

    /// Builds a 64-byte encode lookup table mapping 6-bit indices to ASCII bytes.
    pub fn buildEncodeTable(): [64]u8 {
        let table: [64]u8 = [0; 64];
        let i: usize = 0;
        while (i < ALPHABET_SIZE) {
            table[i] = _.symbols[i];
            i += 1;
        }
        return table;
    }

    /// Builds a 256-byte O(1) decode lookup table mapping ASCII bytes to 6-bit values or `INVALID_VALUE`.
    pub fn buildDecodeTable(): [256]u8 {
        let table: [256]u8 = [INVALID_VALUE; 256];
        let i: usize = 0;
        while (i < ALPHABET_SIZE) {
            table[_.symbols[i] as usize] = i as u8;
            i += 1;
        }
        return table;
    }

    /// Returns `true` if this alphabet has identical symbols to `other`.
    pub fn eql(other: Alphabet): bool {
        let i: usize = 0;
        while (i < ALPHABET_SIZE) {
            if (_.symbols[i] != other.symbols[i]) {
                return false;
            }
            i += 1;
        }
        return true;
    }
}

/// The standard alphabet (with `+` and `/`) specified in RFC 4648 Section 4.
pub const ALPHABET_STANDARD: Alphabet = Alphabet.fromStrUnchecked(
    "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/"
);

/// The URL-safe alphabet (with `-` and `_`) specified in RFC 4648 Section 5.
pub const ALPHABET_URL_SAFE: Alphabet = Alphabet.fromStrUnchecked(
    "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_"
);

/// The `crypt(3)` alphabet (with `.` and `/` as the first two characters).
///
/// Not formally standardized, but widely used by Unix `crypt(3)` implementations.
pub const ALPHABET_CRYPT: Alphabet = Alphabet.fromStrUnchecked(
    "./0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz"
);

/// The `bcrypt` Base64 alphabet.
pub const ALPHABET_BCRYPT: Alphabet = Alphabet.fromStrUnchecked(
    "./ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789"
);

/// The alphabet used in IMAP-modified UTF-7 (with `+` and `,`), per RFC 3501 Section 5.1.3.
pub const ALPHABET_IMAP_MUTF7: Alphabet = Alphabet.fromStrUnchecked(
    "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+,"
);

/// The alphabet used in BinHex 4.0 files.
pub const ALPHABET_BIN_HEX: Alphabet = Alphabet.fromStrUnchecked(
    "!\"#$%&'()*+,-012345689@ABCDEFGHIJKLMNPQRSTUVXYZ[`abcdefhijklmpqr"
);

/// Returns all 6 built-in standard alphabets in canonical order.
pub fn allBuiltinAlphabets(): [6]Alphabet {
    return [
        ALPHABET_STANDARD,
        ALPHABET_URL_SAFE,
        ALPHABET_CRYPT,
        ALPHABET_BCRYPT,
        ALPHABET_IMAP_MUTF7,
        ALPHABET_BIN_HEX,
    ];
}

/// Self-verification suite mirroring `base64::alphabet::tests`.
///
/// Returns `true` if all alphabet validation and preset invariants hold.
@cfg(FEATURE_STD)
pub fn verifyAlphabetSuite(): bool {
    // 1. Detects duplicate at start ('A')
    let dup_start = Alphabet.parse("AACDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/");
    if (dup_start.ok || dup_start.error_info.kind != ParseAlphabetErrorKind.DuplicatedByte || dup_start.error_info.byte != 'A') {
        return false;
    }

    // 2. Detects duplicate at end ('/')
    let dup_end = Alphabet.parse("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789//");
    if (dup_end.ok || dup_end.error_info.kind != ParseAlphabetErrorKind.DuplicatedByte || dup_end.error_info.byte != '/') {
        return false;
    }

    // 3. Detects duplicate in middle ('Z')
    let dup_mid = Alphabet.parse("ABCDEFGHIJKLMNOPQRSTUVWXYZZbcdefghijklmnopqrstuvwxyz0123456789+/");
    if (dup_mid.ok || dup_mid.error_info.kind != ParseAlphabetErrorKind.DuplicatedByte || dup_mid.error_info.byte != 'Z') {
        return false;
    }

    // 4. Detects invalid length (too long and too short)
    let too_long = Alphabet.parse("xxxxxxxxxABCDEFGHIJKLMNOPQRSTUVWXYZZbcdefghijklmnopqrstuvwxyz0123456789+/");
    if (too_long.ok || too_long.error_info.kind != ParseAlphabetErrorKind.InvalidLength) {
        return false;
    }
    let too_short = Alphabet.parse("ABCDEF");
    if (too_short.ok || too_short.error_info.kind != ParseAlphabetErrorKind.InvalidLength) {
        return false;
    }

    // 5. Detects reserved padding byte '='
    let has_pad = Alphabet.parse("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+=");
    if (has_pad.ok || has_pad.error_info.kind != ParseAlphabetErrorKind.ReservedByte || has_pad.error_info.byte != '=') {
        return false;
    }

    // 6. Detects unprintable control byte (0x0C form feed) and DEL (0x7F)
    let mut_buf: [64]u8 = ALPHABET_STANDARD.symbols;
    mut_buf[0] = 0x0C;
    let unprint_ff = Alphabet.parse(mut_buf[0..64]);
    if (unprint_ff.ok || unprint_ff.error_info.kind != ParseAlphabetErrorKind.UnprintableByte || unprint_ff.error_info.byte != 0x0C) {
        return false;
    }
    mut_buf[0] = 127;
    let unprint_del = Alphabet.parse(mut_buf[0..64]);
    if (unprint_del.ok || unprint_del.error_info.kind != ParseAlphabetErrorKind.UnprintableByte || unprint_del.error_info.byte != 127) {
        return false;
    }

    // 7. Builtin presets match validated construction and round-trip via decode tables
    let presets = allBuiltinAlphabets();
    let p_idx: usize = 0;
    while (p_idx < 6) {
        let preset = presets[p_idx];
        let parsed = Alphabet.parse(preset.asStr());
        if (!parsed.ok || !parsed.alphabet.eql(preset)) {
            return false;
        }
        let enc_tbl = preset.buildEncodeTable();
        let dec_tbl = preset.buildDecodeTable();
        let i: usize = 0;
        while (i < 64) {
            let sym = enc_tbl[i];
            if (dec_tbl[sym as usize] != i as u8) {
                return false;
            }
            i += 1;
        }
        if (dec_tbl[PAD_BYTE as usize] != INVALID_VALUE) {
            return false;
        }
        p_idx += 1;
    }

    return true;
}
