// 256-bit unsigned integer `U256` (plus U128, U160, U512 helpers) for alloy-primitives
// Full 4x64-bit limb arithmetic: checked/wrapping/saturating/overflowing ops, mulMod, addMod, sqrt, gcd, hex/dec/RLP/Borsh
const std = @import("std");
import {
    AlloyErr, Ordering, cmpU64, rlpEncodeBytes, rlpDecodeBytes,
} from "./errors.cp";
import {
    HEX_DIGITS_LOWER, hexVal, stripHexPrefix, hexEncodeQuantity,
} from "./hex_codec.cp";
import { B256 } from "./fixed_bytes.cp";

pub struct U256Overflow {
    pub value: U256;
    pub overflow: bool;
}

pub struct U256DivRem {
    pub quotient: U256;
    pub remainder: U256;
}

pub struct U512 {
    // Little-endian limbs: limbs[0] is least significant 64 bits
    pub limbs: [8]u64 = [0, 0, 0, 0, 0, 0, 0, 0];

    pub static fn zero(): U512 {
        return U512{};
    }

    pub static fn fromU256(v: U256): U512 {
        return U512{
            limbs: [v.limbs[0], v.limbs[1], v.limbs[2], v.limbs[3], 0, 0, 0, 0],
        };
    }

    pub fn lowU256(): U256 {
        return U256{ limbs: [_.limbs[0], _.limbs[1], _.limbs[2], _.limbs[3]] };
    }

    pub fn highU256(): U256 {
        return U256{ limbs: [_.limbs[4], _.limbs[5], _.limbs[6], _.limbs[7]] };
    }

    pub fn isZero(): bool {
        return (_.limbs[0] | _.limbs[1] | _.limbs[2] | _.limbs[3] |
                _.limbs[4] | _.limbs[5] | _.limbs[6] | _.limbs[7]) == 0;
    }

    pub fn bit(idx: usize): bool {
        if (idx >= 512) { return false; }
        const limb_idx = idx / 64;
        const shift: u6 = (idx % 64) as u6;
        return ((_.limbs[limb_idx] >> shift) & 1) != 0;
    }

    pub fn bitLen(): usize {
        let i: usize = 8;
        while (i > 0) {
            i -= 1;
            if (_.limbs[i] != 0) {
                return i * 64 + (64 - (@clz(_.limbs[i]) as usize));
            }
        }
        return 0;
    }

    pub fn eql(other: U512): bool {
        let i: usize = 0;
        while (i < 8) {
            if (_.limbs[i] != other.limbs[i]) { return false; }
            i += 1;
        }
        return true;
    }

    pub fn cmp(other: U512): Ordering {
        let i: usize = 8;
        while (i > 0) {
            i -= 1;
            if (_.limbs[i] < other.limbs[i]) { return .Less; }
            if (_.limbs[i] > other.limbs[i]) { return .Greater; }
        }
        return .Equal;
    }

    pub fn wrappingAdd(other: U512): U512 {
        let out = U512{};
        let carry: u128 = 0;
        let i: usize = 0;
        while (i < 8) {
            const sum = (_.limbs[i] as u128) + (other.limbs[i] as u128) + carry;
            out.limbs[i] = (sum & 0xffffffffffffffff) as u64;
            carry = sum >> 64;
            i += 1;
        }
        return out;
    }

    pub fn wrappingSub(other: U512): U512 {
        let out = U512{};
        let borrow: u128 = 0;
        let i: usize = 0;
        while (i < 8) {
            const a = _.limbs[i] as u128;
            const b = (other.limbs[i] as u128) + borrow;
            if (a >= b) {
                out.limbs[i] = (a - b) as u64;
                borrow = 0;
            } else {
                out.limbs[i] = (((1 as u128) << 64) + a - b) as u64;
                borrow = 1;
            }
            i += 1;
        }
        return out;
    }

    pub fn shl1(): U512 {
        let out = U512{};
        let carry: u64 = 0;
        let i: usize = 0;
        while (i < 8) {
            const next_carry = _.limbs[i] >> 63;
            out.limbs[i] = (_.limbs[i] << 1) | carry;
            carry = next_carry;
            i += 1;
        }
        return out;
    }

    // Divide U512 by U256 returning remainder as U256 (for exact 512-bit mulMod)
    pub fn remU256(modulus: U256): !U256 {
        if (modulus.isZero()) {
            return AlloyErr.DivisionByZero;
        }
        const m512 = U512.fromU256(modulus);
        const bits = _.bitLen();
        if (bits == 0) {
            return U256.ZERO;
        }
        let rem = U512.zero();
        let i = bits;
        while (i > 0) {
            i -= 1;
            rem = rem.shl1();
            if (_.bit(i)) {
                rem.limbs[0] |= 1;
            }
            if (rem.cmp(m512).isGe()) {
                rem = rem.wrappingSub(m512);
            }
        }
        return rem.lowU256();
    }
}

pub struct U256 {
    // Little-endian limbs: limbs[0] is bits 0..63, limbs[3] is bits 192..255
    pub limbs: [4]u64 = [0, 0, 0, 0];

    pub const ZERO: U256 = U256{ limbs: [0, 0, 0, 0] };
    pub const ONE: U256 = U256{ limbs: [1, 0, 0, 0] };
    pub const MAX: U256 = U256{
        limbs: [
            0xffffffffffffffff,
            0xffffffffffffffff,
            0xffffffffffffffff,
            0xffffffffffffffff,
        ],
    };
    pub const BITS: usize = 256;
    pub const BYTES: usize = 32;

    pub static fn zero(): U256 {
        return U256.ZERO;
    }

    pub static fn one(): U256 {
        return U256.ONE;
    }

    pub static fn fromU64(v: u64): U256 {
        return U256{ limbs: [v, 0, 0, 0] };
    }

    pub static fn fromU128(v: u128): U256 {
        return U256{
            limbs: [
                (v & 0xffffffffffffffff) as u64,
                (v >> 64) as u64,
                0,
                0,
            ],
        };
    }

    pub static fn fromLimbs(limbs: [4]u64): U256 {
        return U256{ limbs: limbs };
    }

    pub static fn fromBeBytes(bytes: [32]u8): U256 {
        return U256{
            limbs: [
                std.mem.readInt(u64, bytes[24..32], .big),
                std.mem.readInt(u64, bytes[16..24], .big),
                std.mem.readInt(u64, bytes[8..16], .big),
                std.mem.readInt(u64, bytes[0..8], .big),
            ],
        };
    }

    pub static fn fromLeBytes(bytes: [32]u8): U256 {
        return U256{
            limbs: [
                std.mem.readInt(u64, bytes[0..8], .little),
                std.mem.readInt(u64, bytes[8..16], .little),
                std.mem.readInt(u64, bytes[16..24], .little),
                std.mem.readInt(u64, bytes[24..32], .little),
            ],
        };
    }

    pub static fn fromBeSlice(slice: []const u8): !U256 {
        if (slice.len > 32) {
            return AlloyErr.Overflow;
        }
        let buf: [32]u8 = [0; 32];
        const offset = 32 - slice.len;
        @memcpy(buf[offset..32], slice);
        return U256.fromBeBytes(buf);
    }

    pub static fn fromLeSlice(slice: []const u8): !U256 {
        if (slice.len > 32) {
            return AlloyErr.Overflow;
        }
        let buf: [32]u8 = [0; 32];
        @memcpy(buf[0..slice.len], slice);
        return U256.fromLeBytes(buf);
    }

    pub static fn fromB256(b: B256): U256 {
        return U256.fromBeBytes(b.bytes);
    }

    pub fn toBeBytes(): [32]u8 {
        let out: [32]u8 = [0; 32];
        std.mem.writeInt(u64, out[0..8], _.limbs[3], .big);
        std.mem.writeInt(u64, out[8..16], _.limbs[2], .big);
        std.mem.writeInt(u64, out[16..24], _.limbs[1], .big);
        std.mem.writeInt(u64, out[24..32], _.limbs[0], .big);
        return out;
    }

    pub fn toLeBytes(): [32]u8 {
        let out: [32]u8 = [0; 32];
        std.mem.writeInt(u64, out[0..8], _.limbs[0], .little);
        std.mem.writeInt(u64, out[8..16], _.limbs[1], .little);
        std.mem.writeInt(u64, out[16..24], _.limbs[2], .little);
        std.mem.writeInt(u64, out[24..32], _.limbs[3], .little);
        return out;
    }

    pub fn toB256(): B256 {
        return B256.fromArray(_.toBeBytes());
    }

    pub fn toU64(): !u64 {
        if (_.limbs[1] != 0 || _.limbs[2] != 0 || _.limbs[3] != 0) {
            return AlloyErr.Overflow;
        }
        return _.limbs[0];
    }

    pub fn toU128(): !u128 {
        if (_.limbs[2] != 0 || _.limbs[3] != 0) {
            return AlloyErr.Overflow;
        }
        return ((_.limbs[1] as u128) << 64) | (_.limbs[0] as u128);
    }

    pub fn lowU64(): u64 {
        return _.limbs[0];
    }

    pub fn lowU128(): u128 {
        return ((_.limbs[1] as u128) << 64) | (_.limbs[0] as u128);
    }

    pub fn isZero(): bool {
        return (_.limbs[0] | _.limbs[1] | _.limbs[2] | _.limbs[3]) == 0;
    }

    pub fn isOne(): bool {
        return _.limbs[0] == 1 && _.limbs[1] == 0 && _.limbs[2] == 0 && _.limbs[3] == 0;
    }

    pub fn isOdd(): bool {
        return (_.limbs[0] & 1) != 0;
    }

    pub fn isEven(): bool {
        return (_.limbs[0] & 1) == 0;
    }

    pub fn eql(other: U256): bool {
        return _.limbs[0] == other.limbs[0] &&
               _.limbs[1] == other.limbs[1] &&
               _.limbs[2] == other.limbs[2] &&
               _.limbs[3] == other.limbs[3];
    }

    pub fn cmp(other: U256): Ordering {
        let i: usize = 4;
        while (i > 0) {
            i -= 1;
            const c = cmpU64(_.limbs[i], other.limbs[i]);
            if (!c.isEq()) {
                return c;
            }
        }
        return .Equal;
    }

    pub fn lt(other: U256): bool { return _.cmp(other).isLt(); }
    pub fn le(other: U256): bool { return _.cmp(other).isLe(); }
    pub fn gt(other: U256): bool { return _.cmp(other).isGt(); }
    pub fn ge(other: U256): bool { return _.cmp(other).isGe(); }

    pub fn min(other: U256): U256 {
        return if (_.le(other)) U256{ limbs: _.limbs } else other;
    }

    pub fn max(other: U256): U256 {
        return if (_.ge(other)) U256{ limbs: _.limbs } else other;
    }

    pub fn bit(idx: usize): bool {
        if (idx >= 256) { return false; }
        const limb_idx = idx / 64;
        const shift: u6 = (idx % 64) as u6;
        return ((_.limbs[limb_idx] >> shift) & 1) != 0;
    }

    pub fn setBit(*_, idx: usize, val: bool) {
        if (idx >= 256) { return; }
        const limb_idx = idx / 64;
        const shift: u6 = (idx % 64) as u6;
        const mask = (1 as u64) << shift;
        if (val) {
            _.limbs[limb_idx] |= mask;
        } else {
            _.limbs[limb_idx] &= ~mask;
        }
    }

    pub fn leadingZeros(): usize {
        let i: usize = 4;
        let total: usize = 0;
        while (i > 0) {
            i -= 1;
            if (_.limbs[i] == 0) {
                total += 64;
            } else {
                total += @clz(_.limbs[i]) as usize;
                break;
            }
        }
        return total;
    }

    pub fn trailingZeros(): usize {
        let i: usize = 0;
        let total: usize = 0;
        while (i < 4) {
            if (_.limbs[i] == 0) {
                total += 64;
            } else {
                total += @ctz(_.limbs[i]) as usize;
                break;
            }
            i += 1;
        }
        return total;
    }

    pub fn bitLen(): usize {
        return 256 - _.leadingZeros();
    }

    pub fn byteLen(): usize {
        return (_.bitLen() + 7) / 8;
    }

    pub fn countOnes(): usize {
        return (@popCount(_.limbs[0]) as usize) +
               (@popCount(_.limbs[1]) as usize) +
               (@popCount(_.limbs[2]) as usize) +
               (@popCount(_.limbs[3]) as usize);
    }

    pub fn bitAnd(other: U256): U256 {
        return U256{
            limbs: [
                _.limbs[0] & other.limbs[0],
                _.limbs[1] & other.limbs[1],
                _.limbs[2] & other.limbs[2],
                _.limbs[3] & other.limbs[3],
            ],
        };
    }

    pub fn bitOr(other: U256): U256 {
        return U256{
            limbs: [
                _.limbs[0] | other.limbs[0],
                _.limbs[1] | other.limbs[1],
                _.limbs[2] | other.limbs[2],
                _.limbs[3] | other.limbs[3],
            ],
        };
    }

    pub fn bitXor(other: U256): U256 {
        return U256{
            limbs: [
                _.limbs[0] ^ other.limbs[0],
                _.limbs[1] ^ other.limbs[1],
                _.limbs[2] ^ other.limbs[2],
                _.limbs[3] ^ other.limbs[3],
            ],
        };
    }

    pub fn bitNot(): U256 {
        return U256{
            limbs: [~_.limbs[0], ~_.limbs[1], ~_.limbs[2], ~_.limbs[3]],
        };
    }

    pub fn shl(shift: usize): U256 {
        if (shift == 0) { return U256{ limbs: _.limbs }; }
        if (shift >= 256) { return U256.ZERO; }
        const limb_shift = shift / 64;
        const bit_shift: u6 = (shift % 64) as u6;
        let out = U256.ZERO;
        let i: usize = limb_shift;
        while (i < 4) {
            let v = _.limbs[i - limb_shift] << bit_shift;
            if (bit_shift != 0 && i > limb_shift) {
                const inv: u6 = (64 - (bit_shift as usize)) as u6;
                v |= _.limbs[i - limb_shift - 1] >> inv;
            }
            out.limbs[i] = v;
            i += 1;
        }
        return out;
    }

    pub fn shr(shift: usize): U256 {
        if (shift == 0) { return U256{ limbs: _.limbs }; }
        if (shift >= 256) { return U256.ZERO; }
        const limb_shift = shift / 64;
        const bit_shift: u6 = (shift % 64) as u6;
        let out = U256.ZERO;
        let i: usize = 0;
        while (i + limb_shift < 4) {
            let v = _.limbs[i + limb_shift] >> bit_shift;
            if (bit_shift != 0 && i + limb_shift + 1 < 4) {
                const inv: u6 = (64 - (bit_shift as usize)) as u6;
                v |= _.limbs[i + limb_shift + 1] << inv;
            }
            out.limbs[i] = v;
            i += 1;
        }
        return out;
    }

    pub fn overflowingAdd(other: U256): U256Overflow {
        let out = U256.ZERO;
        let carry: u128 = 0;
        let i: usize = 0;
        while (i < 4) {
            const sum = (_.limbs[i] as u128) + (other.limbs[i] as u128) + carry;
            out.limbs[i] = (sum & 0xffffffffffffffff) as u64;
            carry = sum >> 64;
            i += 1;
        }
        return U256Overflow{ value: out, overflow: carry != 0 };
    }

    pub fn wrappingAdd(other: U256): U256 {
        return _.overflowingAdd(other).value;
    }

    pub fn checkedAdd(other: U256): U256? {
        const res = _.overflowingAdd(other);
        if (res.overflow) { return null; }
        return res.value;
    }

    pub fn saturatingAdd(other: U256): U256 {
        const res = _.overflowingAdd(other);
        if (res.overflow) { return U256.MAX; }
        return res.value;
    }

    pub fn overflowingSub(other: U256): U256Overflow {
        let out = U256.ZERO;
        let borrow: u128 = 0;
        let i: usize = 0;
        while (i < 4) {
            const a = _.limbs[i] as u128;
            const b = (other.limbs[i] as u128) + borrow;
            if (a >= b) {
                out.limbs[i] = (a - b) as u64;
                borrow = 0;
            } else {
                out.limbs[i] = (((1 as u128) << 64) + a - b) as u64;
                borrow = 1;
            }
            i += 1;
        }
        return U256Overflow{ value: out, overflow: borrow != 0 };
    }

    pub fn wrappingSub(other: U256): U256 {
        return _.overflowingSub(other).value;
    }

    pub fn checkedSub(other: U256): U256? {
        const res = _.overflowingSub(other);
        if (res.overflow) { return null; }
        return res.value;
    }

    pub fn saturatingSub(other: U256): U256 {
        const res = _.overflowingSub(other);
        if (res.overflow) { return U256.ZERO; }
        return res.value;
    }

    pub fn wrappingNeg(): U256 {
        return _.bitNot().wrappingAdd(U256.ONE);
    }

    pub fn wideningMul(other: U256): U512 {
        let out = U512.zero();
        let i: usize = 0;
        while (i < 4) {
            let carry: u128 = 0;
            let j: usize = 0;
            while (j < 4) {
                const prod = (_.limbs[i] as u128) * (other.limbs[j] as u128) +
                             (out.limbs[i + j] as u128) + carry;
                out.limbs[i + j] = (prod & 0xffffffffffffffff) as u64;
                carry = prod >> 64;
                j += 1;
            }
            out.limbs[i + 4] = carry as u64;
            i += 1;
        }
        return out;
    }

    pub fn overflowingMul(other: U256): U256Overflow {
        const full = _.wideningMul(other);
        const ov = (full.limbs[4] | full.limbs[5] | full.limbs[6] | full.limbs[7]) != 0;
        return U256Overflow{ value: full.lowU256(), overflow: ov };
    }

    pub fn wrappingMul(other: U256): U256 {
        return _.overflowingMul(other).value;
    }

    pub fn checkedMul(other: U256): U256? {
        const res = _.overflowingMul(other);
        if (res.overflow) { return null; }
        return res.value;
    }

    pub fn saturatingMul(other: U256): U256 {
        const res = _.overflowingMul(other);
        if (res.overflow) { return U256.MAX; }
        return res.value;
    }

    pub fn divRem(divisor: U256): !U256DivRem {
        if (divisor.isZero()) {
            return AlloyErr.DivisionByZero;
        }
        const cmp_res = _.cmp(divisor);
        if (cmp_res.isLt()) {
            return U256DivRem{ quotient: U256.ZERO, remainder: U256{ limbs: _.limbs } };
        }
        if (cmp_res.isEq()) {
            return U256DivRem{ quotient: U256.ONE, remainder: U256.ZERO };
        }
        // Fast path: single-limb divisor
        if (divisor.limbs[1] == 0 && divisor.limbs[2] == 0 && divisor.limbs[3] == 0) {
            const d = divisor.limbs[0] as u128;
            let q = U256.ZERO;
            let rem: u128 = 0;
            let i: usize = 4;
            while (i > 0) {
                i -= 1;
                const cur = (rem << 64) | (_.limbs[i] as u128);
                q.limbs[i] = (cur / d) as u64;
                rem = cur % d;
            }
            return U256DivRem{ quotient: q, remainder: U256.fromU64(rem as u64) };
        }
        // Binary long division
        let q = U256.ZERO;
        let rem = U256.ZERO;
        let i = _.bitLen();
        while (i > 0) {
            i -= 1;
            rem = rem.shl(1);
            if (_.bit(i)) {
                rem.limbs[0] |= 1;
            }
            if (rem.ge(divisor)) {
                rem = rem.wrappingSub(divisor);
                q.setBit(i, true);
            }
        }
        return U256DivRem{ quotient: q, remainder: rem };
    }

    pub fn checkedDiv(divisor: U256): U256? {
        const dr = _.divRem(divisor) catch return null;
        return dr.quotient;
    }

    pub fn checkedRem(divisor: U256): U256? {
        const dr = _.divRem(divisor) catch return null;
        return dr.remainder;
    }

    pub fn checkedPow(exp: U256): U256? {
        if (exp.isZero()) {
            return U256.ONE;
        }
        let base = U256{ limbs: _.limbs };
        let e = exp;
        let result = U256.ONE;
        while (!e.isZero()) {
            if (e.isOdd()) {
                result = result.checkedMul(base) orelse return null;
            }
            e = e.shr(1);
            if (!e.isZero()) {
                base = base.checkedMul(base) orelse return null;
            }
        }
        return result;
    }

    pub fn wrappingPow(exp: U256): U256 {
        let base = U256{ limbs: _.limbs };
        let e = exp;
        let result = U256.ONE;
        while (!e.isZero()) {
            if (e.isOdd()) {
                result = result.wrappingMul(base);
            }
            e = e.shr(1);
            if (!e.isZero()) {
                base = base.wrappingMul(base);
            }
        }
        return result;
    }

    pub static fn pow10(exp: u8): !U256 {
        if (exp > 77) {
            return AlloyErr.Overflow;
        }
        return U256.fromU64(10).checkedPow(U256.fromU64(exp as u64)) orelse AlloyErr.Overflow;
    }

    // Exact (self + other) mod modulus without overflow
    pub fn addMod(other: U256, modulus: U256): !U256 {
        if (modulus.isZero()) {
            return AlloyErr.DivisionByZero;
        }
        const dr_a = _.divRem(modulus)?;
        const dr_b = other.divRem(modulus)?;
        const sum = U512.fromU256(dr_a.remainder).wrappingAdd(U512.fromU256(dr_b.remainder));
        return sum.remU256(modulus);
    }

    // Exact (self * other) mod modulus using 512-bit intermediate product
    pub fn mulMod(other: U256, modulus: U256): !U256 {
        if (modulus.isZero()) {
            return AlloyErr.DivisionByZero;
        }
        const full = _.wideningMul(other);
        return full.remU256(modulus);
    }

    // Integer square root floor(sqrt(self)) via Newton-Raphson
    pub fn sqrt(): U256 {
        if (_.isZero() || _.isOne()) {
            return U256{ limbs: _.limbs };
        }
        let x = U256.ONE.shl((_.bitLen() + 1) / 2);
        while (true) {
            const q = (_.divRem(x) catch unreachable).quotient;
            const next = x.wrappingAdd(q).shr(1);
            if (next.ge(x)) {
                return x;
            }
            x = next;
        }
    }

    // Greatest common divisor via Euclidean algorithm
    pub fn gcd(other: U256): U256 {
        let a = U256{ limbs: _.limbs };
        let b = other;
        while (!b.isZero()) {
            const r = (a.divRem(b) catch unreachable).remainder;
            a = b;
            b = r;
        }
        return a;
    }

    pub static fn fromStrRadix(s: string, radix: u8): !U256 {
        if (s.len == 0) {
            return AlloyErr.EmptyInput;
        }
        if (radix < 2 || radix > 36) {
            return AlloyErr.InvalidDigit;
        }
        let acc = U256.ZERO;
        const base = U256.fromU64(radix as u64);
        let i: usize = 0;
        let saw_digit = false;
        while (i < s.len) {
            const c = s[i];
            if (c == '_') {
                i += 1;
                continue;
            }
            const d_opt = digitVal(c, radix);
            const d = d_opt orelse return AlloyErr.InvalidDigit;
            saw_digit = true;
            acc = acc.checkedMul(base) orelse return AlloyErr.Overflow;
            acc = acc.checkedAdd(U256.fromU64(d as u64)) orelse return AlloyErr.Overflow;
            i += 1;
        }
        if (!saw_digit) {
            return AlloyErr.EmptyInput;
        }
        return acc;
    }

    pub static fn fromDecStr(s: string): !U256 {
        return U256.fromStrRadix(s, 10);
    }

    pub static fn fromHexStr(s: string): !U256 {
        const raw = stripHexPrefix(s);
        return U256.fromStrRadix(raw, 16);
    }

    pub static fn fromStr(s: string): !U256 {
        if (s.len >= 2 && s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) {
            return U256.fromStrRadix(s[2..], 16);
        }
        return U256.fromStrRadix(s, 10);
    }

    pub fn toDecString(alloc: std.mem.Allocator): ![]u8 {
        if (_.isZero()) {
            let z = unsafe { alloc.alloc(u8, 1) }?;
            z[0] = '0';
            return z;
        }
        let buf: [80]u8 = [0; 80];
        let pos: usize = 80;
        let cur = U256{ limbs: _.limbs };
        const ten = U256.fromU64(10);
        while (!cur.isZero()) {
            const dr = cur.divRem(ten) catch unreachable;
            pos -= 1;
            buf[pos] = ('0' as u8) + (dr.remainder.limbs[0] as u8);
            cur = dr.quotient;
        }
        let out = unsafe { alloc.alloc(u8, 80 - pos) }?;
        @memcpy(out, buf[pos..80]);
        return out;
    }

    pub fn toHexString(alloc: std.mem.Allocator): ![]u8 {
        const be = _.toBeBytes();
        return hexEncodeQuantity(alloc, &be);
    }

    pub fn toHexPaddedString(alloc: std.mem.Allocator): ![]u8 {
        const b = _.toB256();
        return b.toHex(alloc);
    }

    pub fn rlpEncode(alloc: std.mem.Allocator): ![]u8 {
        const be = _.toBeBytes();
        let start: usize = 0;
        while (start < 32 && be[start] == 0) {
            start += 1;
        }
        let out: std.ArrayListUnmanaged(u8) = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        rlpEncodeBytes(be[start..32], &out, alloc)?;
        return out.toOwnedSlice(alloc);
    }

    pub static fn rlpDecode(input: []const u8): !U256 {
        const decoded = rlpDecodeBytes(input)?;
        if (decoded.payload.len > 0 && decoded.payload[0] == 0) {
            return AlloyErr.InvalidRlpHeader;
        }
        return U256.fromBeSlice(decoded.payload);
    }
}

fn digitVal(c: u8, radix: u8): u8? {
    let v: u8 = 255;
    if (c >= '0' && c <= '9') {
        v = c - '0';
    } else if (c >= 'a' && c <= 'z') {
        v = c - 'a' + 10;
    } else if (c >= 'A' && c <= 'Z') {
        v = c - 'A' + 10;
    }
    if (v < radix) {
        return v;
    }
    return null;
}

// Type aliases for standard unsigned bit widths
pub type U8 = u8;
pub type U16 = u16;
pub type U32 = u32;
pub type U64 = u64;
pub type U128 = u128;

// 160-bit unsigned integer (used for Address <-> U160 conversions)
pub struct U160 {
    pub inner: U256 = U256.ZERO;

    pub const ZERO: U160 = U160{ inner: U256.ZERO };
    pub const MAX: U160 = U160{
        inner: U256{ limbs: [0xffffffffffffffff, 0xffffffffffffffff, 0xffffffff, 0] },
    };

    pub static fn fromBeBytes(bytes: [20]u8): U160 {
        let buf: [32]u8 = [0; 32];
        @memcpy(buf[12..32], &bytes);
        return U160{ inner: U256.fromBeBytes(buf) };
    }

    pub fn toBeBytes(): [20]u8 {
        const full = _.inner.toBeBytes();
        let out: [20]u8 = [0; 20];
        @memcpy(&out, full[12..32]);
        return out;
    }

    pub fn toU256(): U256 {
        return _.inner;
    }

    pub static fn tryFromU256(v: U256): !U160 {
        if (v.gt(U160.MAX.inner)) {
            return AlloyErr.Overflow;
        }
        return U160{ inner: v };
    }

    pub fn eql(other: U160): bool {
        return _.inner.eql(other.inner);
    }
}
