// packages/p521/src/u576.cp
// 576-bit unsigned integer arithmetic (9 little-endian 64-bit limbs) for NIST P-521 (secp521r1).
// Includes 66-byte big-endian SEC1 encoding/decoding, constant-time selection, 576x576 -> 1152-bit
// multiplication, bit extraction, and hex parsing.

pub err P521Error {
    InvalidLength,
    InvalidEncoding,
    OutOfRange,
    NotInvertible,
    NoSquareRoot,
    NotOnCurve,
    InvalidSignature,
    InvalidSecretKey,
    InvalidPublicKey,
    HashToCurveFailed,
    OutOfMemory,
}

/// 576-bit unsigned integer stored as 9 little-endian 64-bit limbs.
pub struct U576 {
    limbs: [9]u64 = [0, 0, 0, 0, 0, 0, 0, 0, 0];

    pub static fn zero(): U576 {
        return U576 { limbs: [0, 0, 0, 0, 0, 0, 0, 0, 0] };
    }

    pub static fn one(): U576 {
        return U576 { limbs: [1, 0, 0, 0, 0, 0, 0, 0, 0] };
    }

    pub static fn fromU64(v: u64): U576 {
        return U576 { limbs: [v, 0, 0, 0, 0, 0, 0, 0, 0] };
    }

    pub static fn fromLimbs(limbs: [9]u64): U576 {
        return U576 { limbs: limbs };
    }

    /// Decode a 66-byte big-endian byte slice (standard P-521 FieldBytes).
    pub static fn fromBeBytes66(bytes: []const u8): P521Error!U576 {
        if (bytes.len != 66) return P521Error.InvalidLength;
        let out: [9]u64 = [0, 0, 0, 0, 0, 0, 0, 0, 0];
        // Top 2 bytes -> limb 8 (bits 512..527)
        out[8] = (@as(u64, bytes[0]) << 8) | @as(u64, bytes[1]);
        // Remaining 64 bytes -> limbs 7 down to 0
        let i: usize = 0;
        while (i < 8) {
            let base: usize = 2 + i * 8;
            let v: u64 = 0;
            let j: usize = 0;
            while (j < 8) {
                v = (v << 8) | @as(u64, bytes[base + j]);
                j += 1;
            }
            out[7 - i] = v;
            i += 1;
        }
        return U576 { limbs: out };
    }

    /// Encode as 66-byte big-endian FieldBytes (standard P-521 representation).
    pub fn toBeBytes66(): [66]u8 {
        let out: [66]u8 = undefined;
        out[0] = @truncate(_.limbs[8] >> 8);
        out[1] = @truncate(_.limbs[8] & 0xFF);
        let i: usize = 0;
        while (i < 8) {
            let limb = _.limbs[7 - i];
            let j: usize = 0;
            while (j < 8) {
                out[2 + i * 8 + j] = @truncate(limb >> @intCast((7 - j) * 8));
                j += 1;
            }
            i += 1;
        }
        return out;
    }

    /// Decode a 72-byte little-endian byte slice.
    pub static fn fromLeBytes72(bytes: []const u8): P521Error!U576 {
        if (bytes.len != 72) return P521Error.InvalidLength;
        let out: [9]u64 = [0, 0, 0, 0, 0, 0, 0, 0, 0];
        let i: usize = 0;
        while (i < 9) {
            let v: u64 = 0;
            let j: usize = 0;
            while (j < 8) {
                v |= @as(u64, bytes[i * 8 + j]) << @intCast(j * 8);
                j += 1;
            }
            out[i] = v;
            i += 1;
        }
        return U576 { limbs: out };
    }

    pub fn toLeBytes72(): [72]u8 {
        let out: [72]u8 = undefined;
        let i: usize = 0;
        while (i < 9) {
            let limb = _.limbs[i];
            let j: usize = 0;
            while (j < 8) {
                out[i * 8 + j] = @truncate(limb >> @intCast(j * 8));
                j += 1;
            }
            i += 1;
        }
        return out;
    }

    /// Parse a big-endian hexadecimal string (up to 144 hex chars).
    pub static fn fromHex(hex_str: []const u8): P521Error!U576 {
        let res = U576.zero();
        let i: usize = 0;
        while (i < hex_str.len) {
            let ch = hex_str[i];
            if (ch == '_' || ch == ' ') {
                i += 1;
                continue;
            }
            let nib: u64 = 0;
            if (ch >= '0' && ch <= '9') {
                nib = @as(u64, ch - '0');
            } else if (ch >= 'a' && ch <= 'f') {
                nib = @as(u64, ch - 'a' + 10);
            } else if (ch >= 'A' && ch <= 'F') {
                nib = @as(u64, ch - 'A' + 10);
            } else {
                return P521Error.InvalidEncoding;
            }
            // Shift left by 4 bits and OR nib
            let k: usize = 8;
            while (k > 0) {
                res.limbs[k] = (res.limbs[k] << 4) | (res.limbs[k - 1] >> 60);
                k -= 1;
            }
            res.limbs[0] = (res.limbs[0] << 4) | nib;
            i += 1;
        }
        return res;
    }

    pub fn isZero(): bool {
        let acc: u64 = 0;
        let i: usize = 0;
        while (i < 9) {
            acc |= _.limbs[i];
            i += 1;
        }
        return acc == 0;
    }

    pub fn isOdd(): bool {
        return (_.limbs[0] & 1) == 1;
    }

    pub fn eq(other: U576): bool {
        let diff: u64 = 0;
        let i: usize = 0;
        while (i < 9) {
            diff |= _.limbs[i] ^ other.limbs[i];
            i += 1;
        }
        return diff == 0;
    }

    /// Constant-time selection: returns `other` if `choice` is true, else `_`.
    pub fn ctSelect(other: U576, choice: bool): U576 {
        let mask: u64 = if (choice) 0xFFFFFFFFFFFFFFFF else 0;
        let inv_mask: u64 = ~mask;
        let out: [9]u64 = [0, 0, 0, 0, 0, 0, 0, 0, 0];
        let i: usize = 0;
        while (i < 9) {
            out[i] = (_.limbs[i] & inv_mask) | (other.limbs[i] & mask);
            i += 1;
        }
        return U576 { limbs: out };
    }

    pub fn cmp(other: U576): i8 {
        let i: usize = 9;
        while (i > 0) {
            i -= 1;
            if (_.limbs[i] < other.limbs[i]) return -1;
            if (_.limbs[i] > other.limbs[i]) return 1;
        }
        return 0;
    }

    pub fn lt(other: U576): bool {
        return _.cmp(other) < 0;
    }

    pub fn le(other: U576): bool {
        return _.cmp(other) <= 0;
    }

    pub fn gt(other: U576): bool {
        return _.cmp(other) > 0;
    }

    pub fn ge(other: U576): bool {
        return _.cmp(other) >= 0;
    }

    pub fn bit(idx: usize): bool {
        if (idx >= 576) return false;
        let limb_idx = idx >> 6;
        let bit_idx: u6 = @intCast(idx & 63);
        return ((_.limbs[limb_idx] >> bit_idx) & 1) == 1;
    }

    pub fn numBits(): usize {
        let i: usize = 9;
        while (i > 0) {
            i -= 1;
            if (_.limbs[i] != 0) {
                let lz: usize = @clz(_.limbs[i]);
                return i * 64 + (64 - lz);
            }
        }
        return 0;
    }

    pub fn shl1(): U576 {
        let out: [9]u64 = [0, 0, 0, 0, 0, 0, 0, 0, 0];
        let i: usize = 8;
        while (i > 0) {
            out[i] = (_.limbs[i] << 1) | (_.limbs[i - 1] >> 63);
            i -= 1;
        }
        out[0] = _.limbs[0] << 1;
        return U576 { limbs: out };
    }

    pub fn shr1(): U576 {
        let out: [9]u64 = [0, 0, 0, 0, 0, 0, 0, 0, 0];
        let i: usize = 0;
        while (i < 8) {
            out[i] = (_.limbs[i] >> 1) | (_.limbs[i + 1] << 63);
            i += 1;
        }
        out[8] = _.limbs[8] >> 1;
        return U576 { limbs: out };
    }

    pub fn shr(shift: usize): U576 {
        if (shift >= 576) return U576.zero();
        let word_shift = shift >> 6;
        let bit_shift: u6 = @intCast(shift & 63);
        let out: [9]u64 = [0, 0, 0, 0, 0, 0, 0, 0, 0];
        let i: usize = 0;
        while (i + word_shift < 9) {
            out[i] = _.limbs[i + word_shift] >> bit_shift;
            if (bit_shift != 0 && i + word_shift + 1 < 9) {
                let inv: u6 = @intCast(64 - @as(usize, bit_shift));
                out[i] |= _.limbs[i + word_shift + 1] << inv;
            }
            i += 1;
        }
        return U576 { limbs: out };
    }

    pub fn getWindow(bit_offset: usize, width: usize): u64 {
        if (bit_offset >= 576 || width == 0) return 0;
        let shifted = _.shr(bit_offset);
        if (width >= 64) return shifted.limbs[0];
        let mask: u64 = (@as(u64, 1) << @intCast(width)) - 1;
        return shifted.limbs[0] & mask;
    }

    pub fn addWithCarry(other: U576): AddResult576 {
        let out: [9]u64 = [0, 0, 0, 0, 0, 0, 0, 0, 0];
        let carry: u128 = 0;
        let i: usize = 0;
        while (i < 9) {
            let sum: u128 = @as(u128, _.limbs[i]) + @as(u128, other.limbs[i]) + carry;
            out[i] = @truncate(sum);
            carry = sum >> 64;
            i += 1;
        }
        return AddResult576 { value: U576 { limbs: out }, carry: carry != 0 };
    }

    pub fn subWithBorrow(other: U576): SubResult576 {
        let out: [9]u64 = [0, 0, 0, 0, 0, 0, 0, 0, 0];
        let borrow: u128 = 0;
        let i: usize = 0;
        while (i < 9) {
            let lhs: u128 = @as(u128, _.limbs[i]);
            let rhs: u128 = @as(u128, other.limbs[i]) + borrow;
            if (lhs >= rhs) {
                out[i] = @truncate(lhs - rhs);
                borrow = 0;
            } else {
                out[i] = @truncate(((@as(u128, 1) << 64) + lhs) - rhs);
                borrow = 1;
            }
            i += 1;
        }
        return SubResult576 { value: U576 { limbs: out }, borrow: borrow != 0 };
    }

    pub fn addWrapping(other: U576): U576 {
        return _.addWithCarry(other).value;
    }

    pub fn subWrapping(other: U576): U576 {
        return _.subWithBorrow(other).value;
    }

    /// Full 576x576 -> 1152-bit schoolbook multiplication (18 little-endian u64 limbs).
    pub fn mulWide(other: U576): [18]u64 {
        let out: [18]u64 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];
        let i: usize = 0;
        while (i < 9) {
            let carry: u128 = 0;
            let j: usize = 0;
            while (j < 9) {
                let prod: u128 = @as(u128, _.limbs[i]) * @as(u128, other.limbs[j]) +
                    @as(u128, out[i + j]) + carry;
                out[i + j] = @truncate(prod);
                carry = prod >> 64;
                j += 1;
            }
            out[i + 9] = @truncate(carry);
            i += 1;
        }
        return out;
    }

    /// Reduce an arbitrary big-endian byte slice modulo `modulus`.
    pub static fn reduceBeBytesMod(bytes: []const u8, modulus: U576): U576 {
        let rem = U576.zero();
        let i: usize = 0;
        while (i < bytes.len) {
            let byte = bytes[i];
            let b: usize = 8;
            while (b > 0) {
                b -= 1;
                let bit_val: u64 = @as(u64, (byte >> @intCast(b)) & 1);
                let top = (rem.limbs[8] >> 63) != 0;
                rem = rem.shl1();
                rem.limbs[0] |= bit_val;
                if (top || rem.ge(modulus)) {
                    rem = rem.subWrapping(modulus);
                }
            }
            i += 1;
        }
        return rem;
    }
}

pub struct AddResult576 {
    value: U576;
    carry: bool;
}

pub struct SubResult576 {
    value: U576;
    borrow: bool;
}
