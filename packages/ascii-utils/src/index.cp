// Source: crates.io/ascii_utils@0.9.3 (https://github.com/tredoe/ascii_utils, MPL-2.0) | Upstream LOC: 385 -> CP LOC: 376 (97.7%)
// ASCII character classification, printable validation, case conversion, and trimming utilities.
// Built on top of CP's native SIMD-accelerated `cap:ascii` and `cap:utf8` standard libraries.

import {
    isAscii as capIsAscii,
    isAlpha as capIsAlpha,
    isDigit as capIsDigit,
    isAlnum as capIsAlnum,
    isHexDigit as capIsHexDigit,
    isSpace as capIsSpace,
    isControl as capIsControl,
    isPrintable as capIsPrintable,
    toLowerByte as capToLowerByte,
    toUpperByte as capToUpperByte,
    trimStart as capTrimStart,
    trimEnd as capTrimEnd,
    trim as capTrim,
    toLower as capToLower,
    toUpper as capToUpper,
    eqIgnoreCase as capEqIgnoreCase,
} from "cap:ascii";
import { decodeCodepoint } from "cap:utf8";

export * from "./table.cp";
export * from "./errors.cp";

import { AsciiError } from "./errors.cp";

/// Static namespace mirroring Rust's `ascii_utils::Check` trait for both `u8` bytes
/// and Unicode scalar codepoints (`u32`).
pub struct Check {
    /// Checks whether byte `b` is an ASCII letter (`a-z` / `A-Z`).
    pub static fn isLetter(b: u8): bool {
        return capIsAlpha(b);
    }

    /// Checks whether byte `b` is an ASCII lowercase letter (`a-z`).
    pub static fn isLower(b: u8): bool {
        return b >= 'a' && b <= 'z';
    }

    /// Checks whether byte `b` is an ASCII uppercase letter (`A-Z`).
    pub static fn isUpper(b: u8): bool {
        return b >= 'A' && b <= 'Z';
    }

    /// Checks whether byte `b` is an ASCII decimal digit (`0-9`).
    pub static fn isDigit(b: u8): bool {
        return capIsDigit(b);
    }

    /// Checks whether byte `b` is an ASCII whitespace character (` `, `\t`, `\n`, `\x0B`, `\x0C`, `\r`).
    pub static fn isSpace(b: u8): bool {
        return capIsSpace(b);
    }

    /// Checks whether byte `b` is an ASCII control character (`0x00..=0x1F` or `0x7F`).
    pub static fn isControl(b: u8): bool {
        return capIsControl(b);
    }

    /// Checks whether byte `b` is an ASCII printable character (`0x20..=0x7E`).
    pub static fn isPrintable(b: u8): bool {
        return capIsPrintable(b);
    }

    /// Checks whether byte `b` is a 7-bit US-ASCII character (`0x00..=0x7F`).
    pub static fn isUsAscii(b: u8): bool {
        return b <= 0x7F;
    }

    /// Checks whether byte `b` is an extended ASCII byte (`0x80..=0xFF`).
    pub static fn isExtended(b: u8): bool {
        return b >= 0x80;
    }

    /// Checks whether Unicode codepoint `cp` is an ASCII letter (`a-z` / `A-Z`).
    pub static fn isLetterChar(cp: u32): bool {
        if (cp > 0x7F) return false;
        return capIsAlpha(u8(cp));
    }

    /// Checks whether Unicode codepoint `cp` is an ASCII lowercase letter (`a-z`).
    pub static fn isLowerChar(cp: u32): bool {
        return cp >= 'a' && cp <= 'z';
    }

    /// Checks whether Unicode codepoint `cp` is an ASCII uppercase letter (`A-Z`).
    pub static fn isUpperChar(cp: u32): bool {
        return cp >= 'A' && cp <= 'Z';
    }

    /// Checks whether Unicode codepoint `cp` is an ASCII decimal digit (`0-9`).
    pub static fn isDigitChar(cp: u32): bool {
        if (cp > 0x7F) return false;
        return capIsDigit(u8(cp));
    }

    /// Checks whether Unicode codepoint `cp` is an ASCII space character.
    pub static fn isSpaceChar(cp: u32): bool {
        if (cp > 0x7F) return false;
        return capIsSpace(u8(cp));
    }

    /// Checks whether Unicode codepoint `cp` is an ASCII control character.
    pub static fn isControlChar(cp: u32): bool {
        if (cp > 0x7F) return false;
        return capIsControl(u8(cp));
    }

    /// Checks whether Unicode codepoint `cp` is an ASCII printable character.
    pub static fn isPrintableChar(cp: u32): bool {
        if (cp > 0x7F) return false;
        return capIsPrintable(u8(cp));
    }

    /// Checks whether Unicode codepoint `cp` is US-ASCII (`0x00..=0x7F`).
    pub static fn isUsAsciiChar(cp: u32): bool {
        return cp <= 0x7F;
    }

    /// Checks whether Unicode codepoint `cp` is in the extended ASCII range (`0x80..=0xFF`).
    pub static fn isExtendedChar(cp: u32): bool {
        return cp >= 0x80 && cp <= 0xFF;
    }
}

/// Reports an `AsciiError` if `name` contains a non-ASCII character or any ASCII control character.
/// Returns `null` when every byte in `name` is printable US-ASCII (`0x20..=0x7E`).
pub fn checkAsciiPrintable(name: []const u8): AsciiError? {
    for (i of 0..name.len) {
        const b = name[i];
        if (capIsPrintable(b)) {
            continue;
        }
        if (capIsControl(b)) {
            return AsciiError.ControlChar(i + 1);
        }
        const decoded = decodeCodepoint(name, i);
        if (decoded.valid) {
            return AsciiError.NonAscii(decoded.codepoint);
        }
        return AsciiError.NonAscii(u32(b));
    }
    return null;
}

/// Returns true if every byte in `s` is 7-bit US-ASCII (SIMD accelerated via `cap:ascii`).
pub fn isAscii(s: []const u8): bool {
    return capIsAscii(s);
}

/// Returns true if `b` is an ASCII alphanumeric byte.
pub fn isAlnum(b: u8): bool {
    return capIsAlnum(b);
}

/// Returns true if `b` is an ASCII hex digit byte.
pub fn isHexDigit(b: u8): bool {
    return capIsHexDigit(b);
}

/// Returns a slice with leading ASCII whitespace removed.
pub fn trimStart(s: []const u8): []const u8 {
    return capTrimStart(s);
}

/// Returns a slice with trailing ASCII whitespace removed.
pub fn trimEnd(s: []const u8): []const u8 {
    return capTrimEnd(s);
}

/// Returns a slice with leading and trailing ASCII whitespace removed.
pub fn trim(s: []const u8): []const u8 {
    return capTrim(s);
}

/// Converts a single ASCII byte to lowercase.
pub fn toLowerByte(b: u8): u8 {
    return capToLowerByte(b);
}

/// Converts a single ASCII byte to uppercase.
pub fn toUpperByte(b: u8): u8 {
    return capToUpperByte(b);
}

/// Writes ASCII-lowercased bytes of `s` into `out` and returns bytes written.
pub fn toLower(s: []const u8, out: []u8): usize {
    return capToLower(s, out);
}

/// Writes ASCII-uppercased bytes of `s` into `out` and returns bytes written.
pub fn toUpper(s: []const u8, out: []u8): usize {
    return capToUpper(s, out);
}

/// Compares two strings for equality ignoring ASCII case.
pub fn eqIgnoreCase(a: []const u8, b: []const u8): bool {
    return capEqIgnoreCase(a, b);
}
