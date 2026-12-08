// Common byte-slice cursor, SWAR 8-digit detection, and AdjustedMantissa for fast-float2.
// Ported 1:1 from crates.io/fast-float2@0.2.4 src/common.rs.

import { isDigit } from "cap:ascii";

/// Cursor over an immutable ASCII byte slice for fast-path float scanning.
pub struct AsciiStr {
    pub data: []const u8,
    pub pos: usize,

    pub static fn init(s: []const u8): AsciiStr {
        return AsciiStr {
            data: s,
            pos: 0,
        };
    }

    pub fn len(): usize {
        return _.data.len - _.pos;
    }

    pub fn isEmpty(): bool {
        return _.pos >= _.data.len;
    }

    pub fn remaining(): []const u8 {
        return _.data[_.pos..];
    }

    pub fn stepBy(*_, n: usize) {
        _.pos += n;
    }

    pub fn step(*_) {
        _.pos += 1;
    }

    pub fn stepIf(*_, c: u8): bool {
        if (_.pos < _.data.len && _.data[_.pos] == c) {
            _.pos += 1;
            return true;
        }
        return false;
    }

    pub fn firstUnchecked(): u8 {
        return _.data[_.pos];
    }

    pub fn first(): u8? {
        if (_.pos >= _.data.len) {
            return null;
        }
        return _.data[_.pos];
    }

    pub fn firstIs(c: u8): bool {
        if (_.pos >= _.data.len) {
            return false;
        }
        return _.data[_.pos] == c;
    }

    pub fn firstIs2(c1: u8, c2: u8): bool {
        if (_.pos >= _.data.len) {
            return false;
        }
        const ch = _.data[_.pos];
        return ch == c1 || ch == c2;
    }

    pub fn firstIsDigit(): bool {
        if (_.pos >= _.data.len) {
            return false;
        }
        return isDigit(_.data[_.pos]);
    }

    pub fn firstDigit(): u8? {
        if (_.pos >= _.data.len) {
            return null;
        }
        const ch = _.data[_.pos];
        if (isDigit(ch)) {
            return ch - '0';
        }
        return null;
    }

    pub fn tryReadDigit(*_): u8? {
        if (_.pos >= _.data.len) {
            return null;
        }
        const ch = _.data[_.pos];
        if (isDigit(ch)) {
            _.pos += 1;
            return ch - '0';
        }
        return null;
    }

    pub fn tryReadU64(): u64? {
        if (_.len() >= 8) {
            return readU64Le(_.data[_.pos..]);
        }
        return null;
    }

    pub fn offsetFrom(other: AsciiStr): usize {
        return _.pos - other.pos;
    }
}

/// Read a little-endian u64 from the first 8 bytes of `s`.
pub fn readU64Le(s: []const u8): u64 {
    let acc: u64 = 0;
    for (i of 0..8) {
        const shift: u6 = @intCast(i * 8);
        acc |= @as(u64, s[i]) << shift;
    }
    return acc;
}

/// Write a little-endian u64 into the first 8 bytes of `dst`.
pub fn writeU64Le(dst: []u8, value: u64) {
    for (i of 0..8) {
        const shift: u6 = @intCast(i * 8);
        dst[i] = @truncate(value >> shift);
    }
}

/// SWAR check whether all 8 bytes in a little-endian u64 are ASCII digits '0'..'9'.
pub fn is8Digits(v: u64): bool {
    const a: u64 = v +% 0x4646_4646_4646_4646;
    const b: u64 = v -% 0x3030_3030_3030_3030;
    return ((a | b) & 0x8080_8080_8080_8080) == 0;
}

/// Check if the first byte of `s` equals `c`.
pub fn checkFirst(s: []const u8, c: u8): bool {
    return s.len > 0 && s[0] == c;
}

/// Check if the first byte of `s` equals `c1` or `c2`.
pub fn checkFirst2(s: []const u8, c1: u8, c2: u8): bool {
    return s.len > 0 && (s[0] == c1 || s[0] == c2);
}

/// Case-insensitive ASCII prefix equality against lowercase ASCII bytes `u`.
pub fn eqIgnoreCase(s: []const u8, u: []const u8): bool {
    if (s.len < u.len) {
        return false;
    }
    let diff: u8 = 0;
    for (i of 0..u.len) {
        const a = s[i];
        const b = u[i];
        const la: u8 = if (a >= 'A' && a <= 'Z') a + 32 else a;
        const lb: u8 = if (b >= 'A' && b <= 'Z') b + 32 else b;
        diff |= la ^ lb;
    }
    return diff == 0;
}

/// Advance slice by `n` bytes.
pub fn advanceSlice(s: []const u8, n: usize): []const u8 {
    return s[n..];
}

/// Skip leading occurrences of byte `c`.
pub fn skipChars(s: []const u8, c: u8): []const u8 {
    let idx: usize = 0;
    while (idx < s.len && s[idx] == c) {
        idx += 1;
    }
    return s[idx..];
}

/// Mantissa and biased binary exponent produced by Eisel-Lemire or exact fallback.
pub struct AdjustedMantissa {
    pub mantissa: u64,
    pub power2: i32,

    pub static fn zeroPow2(power2: i32): AdjustedMantissa {
        return AdjustedMantissa {
            mantissa: 0,
            power2: power2,
        };
    }

    pub fn eql(other: AdjustedMantissa): bool {
        return _.mantissa == other.mantissa && _.power2 == other.power2;
    }
}
