// packages/elliptic/src/bigint_mod.cp
// Fixed-size 640-bit unsigned big integer and modular prime-field arithmetic
// Supports all elliptic curves up to NIST P-521 (521 bits) with zero heap allocation.

const std = @import("std");

pub const LIMBS: usize = 10;
pub const WIDE_LIMBS: usize = 20;
pub const MAX_BITS: usize = 640;
pub const MAX_BYTES: usize = 80;

pub const BigIntError = error{
    InvalidHex,
    DivisionByZero,
    NoModularInverse,
    NotQuadraticResidue,
    BufferTooSmall,
    OutOfMemory,
};

pub struct AddResult {
    pub value: BigUint,
    pub carry: u64,
}

pub struct SubResult {
    pub value: BigUint,
    pub borrow: u64,
}

pub struct DivRemResult {
    pub quot: BigUint,
    pub rem: BigUint,
}

pub struct BigUintWide {
    pub limbs: [WIDE_LIMBS]u64,

    pub static fn zero(): BigUintWide {
        return BigUintWide{ limbs: [0; WIDE_LIMBS] };
    }

    pub static fn fromBigUint(v: BigUint): BigUintWide {
        let out = BigUintWide.zero();
        for (i of 0..LIMBS) {
            out.limbs[i] = v.limbs[i];
        }
        return out;
    }

    pub fn isZero(): bool {
        for (i of 0..WIDE_LIMBS) {
            if (_.limbs[i] != 0) return false;
        }
        return true;
    }

    pub fn bitLength(): usize {
        let idx: usize = WIDE_LIMBS;
        while (idx > 0) {
            idx -= 1;
            const w = _.limbs[idx];
            if (w != 0) {
                const lz: usize = @intCast(@clz(w));
                return idx * 64 + (64 - lz);
            }
        }
        return 0;
    }

    pub fn getBit(bit_idx: usize): u1 {
        const limb_idx = bit_idx / 64;
        if (limb_idx >= WIDE_LIMBS) return 0;
        const shift: u6 = @intCast(bit_idx % 64);
        return @intCast((_.limbs[limb_idx] >> shift) & 1);
    }

    pub fn lowBigUint(): BigUint {
        let out = BigUint.zero();
        for (i of 0..LIMBS) {
            out.limbs[i] = _.limbs[i];
        }
        return out;
    }
}

pub struct BigUint {
    pub limbs: [LIMBS]u64,

    pub static fn zero(): BigUint {
        return BigUint{ limbs: [0; LIMBS] };
    }

    pub static fn one(): BigUint {
        let out = BigUint.zero();
        out.limbs[0] = 1;
        return out;
    }

    pub static fn two(): BigUint {
        let out = BigUint.zero();
        out.limbs[0] = 2;
        return out;
    }

    pub static fn three(): BigUint {
        let out = BigUint.zero();
        out.limbs[0] = 3;
        return out;
    }

    pub static fn fromU64(v: u64): BigUint {
        let out = BigUint.zero();
        out.limbs[0] = v;
        return out;
    }

    pub static fn fromHex(hex_str: string): BigUint! {
        let s = hex_str;
        if (s.len >= 2 && s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) {
            s = s[2..];
        }
        let acc = BigUint.zero();
        let saw_digit = false;
        for (i of 0..s.len) {
            const c = s[i];
            if (c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '_') {
                continue;
            }
            const nib = hexCharToNibble(c) orelse return BigIntError.InvalidHex;
            saw_digit = true;
            acc = acc.shl(4);
            acc.limbs[0] |= @as(u64, nib);
        }
        if (!saw_digit) {
            return BigIntError.InvalidHex;
        }
        return acc;
    }

    pub static fn fromHexUnchecked(hex_str: string): BigUint {
        return BigUint.fromHex(hex_str) catch BigUint.zero();
    }

    pub static fn fromBytesBE(bytes: []const u8): BigUint {
        let acc = BigUint.zero();
        let start: usize = 0;
        if (bytes.len > MAX_BYTES) {
            start = bytes.len - MAX_BYTES;
        }
        let i: usize = start;
        while (i < bytes.len) {
            acc = acc.shl(8);
            acc.limbs[0] |= @as(u64, bytes[i]);
            i += 1;
        }
        return acc;
    }

    pub static fn fromBytesLE(bytes: []const u8): BigUint {
        let acc = BigUint.zero();
        const limit = if (bytes.len > MAX_BYTES) MAX_BYTES else bytes.len;
        let i: usize = limit;
        while (i > 0) {
            i -= 1;
            acc = acc.shl(8);
            acc.limbs[0] |= @as(u64, bytes[i]);
        }
        return acc;
    }

    pub fn isZero(): bool {
        for (i of 0..LIMBS) {
            if (_.limbs[i] != 0) return false;
        }
        return true;
    }

    pub fn isOne(): bool {
        if (_.limbs[0] != 1) return false;
        for (i of 1..LIMBS) {
            if (_.limbs[i] != 0) return false;
        }
        return true;
    }

    pub fn isOdd(): bool {
        return (_.limbs[0] & 1) == 1;
    }

    pub fn isEven(): bool {
        return (_.limbs[0] & 1) == 0;
    }

    pub fn andLow(mask: u64): u64 {
        return _.limbs[0] & mask;
    }

    pub fn cmp(other: BigUint): i32 {
        let idx: usize = LIMBS;
        while (idx > 0) {
            idx -= 1;
            if (_.limbs[idx] < other.limbs[idx]) return -1;
            if (_.limbs[idx] > other.limbs[idx]) return 1;
        }
        return 0;
    }

    pub fn cmpU64(v: u64): i32 {
        for (i of 1..LIMBS) {
            if (_.limbs[i] != 0) return 1;
        }
        if (_.limbs[0] < v) return -1;
        if (_.limbs[0] > v) return 1;
        return 0;
    }

    pub fn eq(other: BigUint): bool {
        for (i of 0..LIMBS) {
            if (_.limbs[i] != other.limbs[i]) return false;
        }
        return true;
    }

    pub fn lt(other: BigUint): bool {
        return _.cmp(other) < 0;
    }

    pub fn le(other: BigUint): bool {
        return _.cmp(other) <= 0;
    }

    pub fn gt(other: BigUint): bool {
        return _.cmp(other) > 0;
    }

    pub fn ge(other: BigUint): bool {
        return _.cmp(other) >= 0;
    }

    pub fn ctEq(other: BigUint): bool {
        let diff: u64 = 0;
        for (i of 0..LIMBS) {
            diff |= _.limbs[i] ^ other.limbs[i];
        }
        return diff == 0;
    }

    pub static fn ctSelect(cond: bool, a: BigUint, b: BigUint): BigUint {
        const mask: u64 = if (cond) 0xFFFFFFFFFFFFFFFF else 0;
        const nmask: u64 = ~mask;
        let out = BigUint.zero();
        for (i of 0..LIMBS) {
            out.limbs[i] = (a.limbs[i] & mask) | (b.limbs[i] & nmask);
        }
        return out;
    }

    pub fn bitLength(): usize {
        let idx: usize = LIMBS;
        while (idx > 0) {
            idx -= 1;
            const w = _.limbs[idx];
            if (w != 0) {
                const lz: usize = @intCast(@clz(w));
                return idx * 64 + (64 - lz);
            }
        }
        return 0;
    }

    pub fn byteLength(): usize {
        const bits = _.bitLength();
        if (bits == 0) return 0;
        return (bits + 7) / 8;
    }

    pub fn trailingZeros(): usize {
        let i: usize = 0;
        while (i < LIMBS) {
            if (_.limbs[i] != 0) {
                const tz: usize = @intCast(@ctz(_.limbs[i]));
                return i * 64 + tz;
            }
            i += 1;
        }
        return MAX_BITS;
    }

    pub fn getBit(bit_idx: usize): u1 {
        const limb_idx = bit_idx / 64;
        if (limb_idx >= LIMBS) return 0;
        const shift: u6 = @intCast(bit_idx % 64);
        return @intCast((_.limbs[limb_idx] >> shift) & 1);
    }

    pub fn setBit(*_, bit_idx: usize) {
        const limb_idx = bit_idx / 64;
        if (limb_idx >= LIMBS) return;
        const shift: u6 = @intCast(bit_idx % 64);
        _.limbs[limb_idx] |= (@as(u64, 1) << shift);
    }

    pub fn shl1(): BigUint {
        let out = BigUint.zero();
        let carry: u64 = 0;
        for (i of 0..LIMBS) {
            const w = _.limbs[i];
            out.limbs[i] = (w << 1) | carry;
            carry = w >> 63;
        }
        return out;
    }

    pub fn shr1(): BigUint {
        let out = BigUint.zero();
        let carry: u64 = 0;
        let idx: usize = LIMBS;
        while (idx > 0) {
            idx -= 1;
            const w = _.limbs[idx];
            out.limbs[idx] = (w >> 1) | (carry << 63);
            carry = w & 1;
        }
        return out;
    }

    pub fn shl(bits: usize): BigUint {
        if (bits == 0) return _;
        if (bits >= MAX_BITS) return BigUint.zero();
        const word_shift = bits / 64;
        const bit_shift = bits % 64;
        let out = BigUint.zero();
        if (bit_shift == 0) {
            let i: usize = word_shift;
            while (i < LIMBS) {
                out.limbs[i] = _.limbs[i - word_shift];
                i += 1;
            }
            return out;
        }
        const ls: u6 = @intCast(bit_shift);
        const rs: u6 = @intCast(64 - bit_shift);
        let i: usize = word_shift;
        while (i < LIMBS) {
            const src = i - word_shift;
            let v = _.limbs[src] << ls;
            if (src > 0) {
                v |= _.limbs[src - 1] >> rs;
            }
            out.limbs[i] = v;
            i += 1;
        }
        return out;
    }

    pub fn shr(bits: usize): BigUint {
        if (bits == 0) return _;
        if (bits >= MAX_BITS) return BigUint.zero();
        const word_shift = bits / 64;
        const bit_shift = bits % 64;
        let out = BigUint.zero();
        const limit = LIMBS - word_shift;
        if (bit_shift == 0) {
            let i: usize = 0;
            while (i < limit) {
                out.limbs[i] = _.limbs[i + word_shift];
                i += 1;
            }
            return out;
        }
        const rs: u6 = @intCast(bit_shift);
        const ls: u6 = @intCast(64 - bit_shift);
        let i: usize = 0;
        while (i < limit) {
            const src = i + word_shift;
            let v = _.limbs[src] >> rs;
            if (src + 1 < LIMBS) {
                v |= _.limbs[src + 1] << ls;
            }
            out.limbs[i] = v;
            i += 1;
        }
        return out;
    }

    pub fn addWithCarry(other: BigUint): AddResult {
        let out = BigUint.zero();
        let carry: u128 = 0;
        for (i of 0..LIMBS) {
            const sum: u128 = @as(u128, _.limbs[i]) + @as(u128, other.limbs[i]) + carry;
            out.limbs[i] = @truncate(sum);
            carry = sum >> 64;
        }
        return AddResult{ value: out, carry: @truncate(carry) };
    }

    pub fn add(other: BigUint): BigUint {
        return _.addWithCarry(other).value;
    }

    pub fn addU64(v: u64): BigUint {
        let out = BigUint{ limbs: _.limbs };
        let carry: u128 = @as(u128, v);
        for (i of 0..LIMBS) {
            const sum: u128 = @as(u128, out.limbs[i]) + carry;
            out.limbs[i] = @truncate(sum);
            carry = sum >> 64;
            if (carry == 0) break;
        }
        return out;
    }

    pub fn subWithBorrow(other: BigUint): SubResult {
        let out = BigUint.zero();
        let borrow: u64 = 0;
        for (i of 0..LIMBS) {
            const a = _.limbs[i];
            const b = other.limbs[i];
            const sub1 = @subWithOverflow(a, b);
            const sub2 = @subWithOverflow(sub1[0], borrow);
            out.limbs[i] = sub2[0];
            borrow = @as(u64, sub1[1]) + @as(u64, sub2[1]);
        }
        return SubResult{ value: out, borrow: borrow };
    }

    pub fn sub(other: BigUint): BigUint {
        return _.subWithBorrow(other).value;
    }

    pub fn subU64(v: u64): BigUint {
        return _.sub(BigUint.fromU64(v));
    }

    pub fn mulU64(v: u64): BigUint {
        let out = BigUint.zero();
        let carry: u128 = 0;
        for (i of 0..LIMBS) {
            const prod: u128 = @as(u128, _.limbs[i]) * @as(u128, v) + carry;
            out.limbs[i] = @truncate(prod);
            carry = prod >> 64;
        }
        return out;
    }

    pub fn mulWide(other: BigUint): BigUintWide {
        let out = BigUintWide.zero();
        let i: usize = 0;
        while (i < LIMBS) {
            const ai = _.limbs[i];
            if (ai == 0) {
                i += 1;
                continue;
            }
            let carry: u128 = 0;
            let j: usize = 0;
            while (j < LIMBS) {
                const k = i + j;
                const prod: u128 = @as(u128, ai) * @as(u128, other.limbs[j]) + @as(u128, out.limbs[k]) + carry;
                out.limbs[k] = @truncate(prod);
                carry = prod >> 64;
                j += 1;
            }
            out.limbs[i + LIMBS] += @as(u64, @truncate(carry));
            i += 1;
        }
        return out;
    }

    pub fn sqrWide(): BigUintWide {
        return _.mulWide(_);
    }

    pub fn mul(other: BigUint): BigUint {
        return _.mulWide(other).lowBigUint();
    }

    pub fn divRem(divisor: BigUint): DivRemResult! {
        if (divisor.isZero()) {
            return BigIntError.DivisionByZero;
        }
        const cmp_res = _.cmp(divisor);
        if (cmp_res < 0) {
            return DivRemResult{ quot: BigUint.zero(), rem: _ };
        }
        if (cmp_res == 0) {
            return DivRemResult{ quot: BigUint.one(), rem: BigUint.zero() };
        }
        let quot = BigUint.zero();
        let rem = BigUint.zero();
        let bit: usize = _.bitLength();
        while (bit > 0) {
            bit -= 1;
            rem = rem.shl1();
            if (_.getBit(bit) == 1) {
                rem.limbs[0] |= 1;
            }
            if (rem.ge(divisor)) {
                rem = rem.sub(divisor);
                quot.setBit(bit);
            }
        }
        return DivRemResult{ quot: quot, rem: rem };
    }

    pub fn mod(modulus: BigUint): BigUint {
        const res = _.divRem(modulus) catch return BigUint.zero();
        return res.rem;
    }

    pub static fn modWide(wide: BigUintWide, modulus: BigUint): BigUint {
        if (modulus.isZero()) return BigUint.zero();
        const total_bits = wide.bitLength();
        if (total_bits == 0) return BigUint.zero();
        const mod_bits = modulus.bitLength();
        if (total_bits < mod_bits) {
            return wide.lowBigUint();
        }
        let rem = BigUint.zero();
        let bit: usize = total_bits;
        while (bit > 0) {
            bit -= 1;
            const top_carry: u64 = rem.limbs[LIMBS - 1] >> 63;
            rem = rem.shl1();
            if (wide.getBit(bit) == 1) {
                rem.limbs[0] |= 1;
            }
            if (top_carry != 0 || rem.ge(modulus)) {
                rem = rem.sub(modulus);
            }
        }
        return rem;
    }

    pub fn modAdd(other: BigUint, modulus: BigUint): BigUint {
        const a = if (_.ge(modulus)) _.mod(modulus) else _;
        const b = if (other.ge(modulus)) other.mod(modulus) else other;
        const sum = a.addWithCarry(b);
        if (sum.carry != 0 || sum.value.ge(modulus)) {
            return sum.value.sub(modulus);
        }
        return sum.value;
    }

    pub fn modSub(other: BigUint, modulus: BigUint): BigUint {
        const a = if (_.ge(modulus)) _.mod(modulus) else _;
        const b = if (other.ge(modulus)) other.mod(modulus) else other;
        if (a.ge(b)) {
            return a.sub(b);
        }
        return a.add(modulus).sub(b);
    }

    pub fn modNeg(modulus: BigUint): BigUint {
        const a = if (_.ge(modulus)) _.mod(modulus) else _;
        if (a.isZero()) return BigUint.zero();
        return modulus.sub(a);
    }

    pub fn modMul(other: BigUint, modulus: BigUint): BigUint {
        const wide = _.mulWide(other);
        return BigUint.modWide(wide, modulus);
    }

    pub fn modSqr(modulus: BigUint): BigUint {
        const wide = _.sqrWide();
        return BigUint.modWide(wide, modulus);
    }

    pub fn modPow(exp: BigUint, modulus: BigUint): BigUint {
        if (modulus.isOne()) return BigUint.zero();
        let result = BigUint.one();
        let base = _.mod(modulus);
        const bits = exp.bitLength();
        let i: usize = 0;
        while (i < bits) {
            if (exp.getBit(i) == 1) {
                result = result.modMul(base, modulus);
            }
            base = base.modSqr(modulus);
            i += 1;
        }
        return result;
    }

    // Binary Extended Euclidean Algorithm for modular inverse (works for any odd modulus)
    pub fn modInv(modulus: BigUint): BigUint! {
        if (modulus.isZero() || modulus.isOne()) {
            return BigIntError.NoModularInverse;
        }
        let u = _.mod(modulus);
        if (u.isZero()) {
            return BigIntError.NoModularInverse;
        }
        if (u.isOne()) {
            return BigUint.one();
        }
        // Fast path for odd modulus using binary extended GCD
        if (modulus.isOdd()) {
            let v = modulus;
            let x1 = BigUint.one();
            let x2 = BigUint.zero();
            while (!u.isOne() && !v.isOne()) {
                while (u.isEven()) {
                    u = u.shr1();
                    if (x1.isEven()) {
                        x1 = x1.shr1();
                    } else {
                        const s = x1.addWithCarry(modulus);
                        x1 = s.value.shr1();
                        if (s.carry != 0) {
                            x1.limbs[LIMBS - 1] |= (@as(u64, 1) << 63);
                        }
                    }
                }
                while (v.isEven()) {
                    v = v.shr1();
                    if (x2.isEven()) {
                        x2 = x2.shr1();
                    } else {
                        const s = x2.addWithCarry(modulus);
                        x2 = s.value.shr1();
                        if (s.carry != 0) {
                            x2.limbs[LIMBS - 1] |= (@as(u64, 1) << 63);
                        }
                    }
                }
                if (u.ge(v)) {
                    u = u.sub(v);
                    x1 = x1.modSub(x2, modulus);
                } else {
                    v = v.sub(u);
                    x2 = x2.modSub(x1, modulus);
                }
                if (u.isZero() || v.isZero()) {
                    return BigIntError.NoModularInverse;
                }
            }
            if (u.isOne()) {
                return x1.mod(modulus);
            }
            return x2.mod(modulus);
        }
        // Fallback for even modulus via standard extended Euclidean algorithm
        let r0 = modulus;
        let r1 = u;
        let t0 = BigUint.zero();
        let t1 = BigUint.one();
        while (!r1.isZero()) {
            const dr = try r0.divRem(r1);
            const qt = dr.quot.modMul(t1, modulus);
            const next_t = t0.modSub(qt, modulus);
            r0 = r1;
            r1 = dr.rem;
            t0 = t1;
            t1 = next_t;
        }
        if (!r0.isOne()) {
            return BigIntError.NoModularInverse;
        }
        return t0.mod(modulus);
    }

    // Modular square root modulo an odd prime p
    // Handles p == 3 (mod 4), p == 5 (mod 8), and general Tonelli-Shanks for p == 1 (mod 8).
    pub fn modSqrt(p: BigUint): BigUint? {
        const a = _.mod(p);
        if (a.isZero()) return BigUint.zero();
        if (a.isOne()) return BigUint.one();

        const p_mod4 = p.andLow(3);
        if (p_mod4 == 3) {
            // r = a^((p + 1) / 4) mod p
            const exp = p.addU64(1).shr(2);
            const r = a.modPow(exp, p);
            if (r.modSqr(p).eq(a)) return r;
            return null;
        }

        const p_mod8 = p.andLow(7);
        if (p_mod8 == 5) {
            // Fast path for p == 5 (mod 8), e.g., p25519 = 2^255 - 19
            const exp = p.addU64(3).shr(3);
            const beta = a.modPow(exp, p);
            const b2 = beta.modSqr(p);
            if (b2.eq(a)) return beta;
            const neg_a = a.modNeg(p);
            if (b2.eq(neg_a)) {
                const sqrt_m1 = BigUint.two().modPow(p.subU64(1).shr(2), p);
                const r = beta.modMul(sqrt_m1, p);
                if (r.modSqr(p).eq(a)) return r;
            }
            return null;
        }

        // General Tonelli-Shanks algorithm (e.g., NIST P-224 where p == 1 mod 8)
        const p_minus_1 = p.subU64(1);
        const half_pm1 = p_minus_1.shr1();
        if (!a.modPow(half_pm1, p).isOne()) {
            return null;
        }

        const s = p_minus_1.trailingZeros();
        const q = p_minus_1.shr(s);

        // Find quadratic non-residue z
        let z = BigUint.two();
        while (z.modPow(half_pm1, p).isOne()) {
            z = z.addU64(1);
        }

        let m = s;
        let c = z.modPow(q, p);
        let t = a.modPow(q, p);
        let r = a.modPow(q.addU64(1).shr1(), p);

        while (!t.isOne()) {
            let tt = t;
            let i: usize = 0;
            while (!tt.isOne() && i < m) {
                tt = tt.modSqr(p);
                i += 1;
            }
            if (i == m) return null;
            let b = c;
            let shifts = m - i - 1;
            while (shifts > 0) {
                b = b.modSqr(p);
                shifts -= 1;
            }
            m = i;
            c = b.modSqr(p);
            t = t.modMul(c, p);
            r = r.modMul(b, p);
        }

        if (r.modSqr(p).eq(a)) return r;
        return null;
    }

    pub fn toBytesBE(out: []u8) {
        for (i of 0..out.len) {
            out[i] = 0;
        }
        let byte_idx: usize = 0;
        while (byte_idx < out.len) {
            const limb_idx = byte_idx / 8;
            const shift: u6 = @intCast((byte_idx % 8) * 8);
            const val: u8 = if (limb_idx < LIMBS) @truncate(_.limbs[limb_idx] >> shift) else 0;
            out[out.len - 1 - byte_idx] = val;
            byte_idx += 1;
        }
    }

    pub fn toBytesLE(out: []u8) {
        let i: usize = 0;
        while (i < out.len) {
            const limb_idx = i / 8;
            const shift: u6 = @intCast((i % 8) * 8);
            out[i] = if (limb_idx < LIMBS) @truncate(_.limbs[limb_idx] >> shift) else 0;
            i += 1;
        }
    }

    pub fn toBytesBEAlloc(alloc: std.mem.Allocator, min_len: usize): ([]u8)! {
        const bl = _.byteLength();
        const actual_len = if (bl > min_len) bl else (if (min_len > 0) min_len else 1);
        const buf = try unsafe { alloc.alloc(u8, actual_len) };
        _.toBytesBE(buf);
        return buf;
    }

    pub fn toBytesLEAlloc(alloc: std.mem.Allocator, min_len: usize): ([]u8)! {
        const bl = _.byteLength();
        const actual_len = if (bl > min_len) bl else (if (min_len > 0) min_len else 1);
        const buf = try unsafe { alloc.alloc(u8, actual_len) };
        _.toBytesLE(buf);
        return buf;
    }

    pub fn toHexAlloc(alloc: std.mem.Allocator, min_bytes: usize): ([]u8)! {
        const bytes = try _.toBytesBEAlloc(alloc, min_bytes);
        defer { unsafe { alloc.free(bytes); } }
        let hex = try unsafe { alloc.alloc(u8, bytes.len * 2) };
        const digits = "0123456789abcdef";
        for (i of 0..bytes.len) {
            const b = bytes[i];
            hex[i * 2] = digits[b >> 4];
            hex[i * 2 + 1] = digits[b & 0x0f];
        }
        return hex;
    }

    pub fn toHexUnpadded(alloc: std.mem.Allocator): ([]u8)! {
        if (_.isZero()) {
            let z = try unsafe { alloc.alloc(u8, 1) };
            z[0] = '0';
            return z;
        }
        const bl = _.byteLength();
        const full = try _.toHexAlloc(alloc, bl);
        if (full.len > 1 && full[0] == '0') {
            const trimmed = try unsafe { alloc.alloc(u8, full.len - 1) };
            @memcpy(trimmed, full[1..]);
            unsafe { alloc.free(full); }
            return trimmed;
        }
        return full;
    }
}

pub enum PrimeKind {
    General,
    K256,
    P25519,
    P192,
    P224,
    P256,
    P384,
    P521,
}

pub struct RedCtx {
    pub m: BigUint,
    pub kind: PrimeKind,

    pub static fn init(modulus: BigUint, kind: PrimeKind): RedCtx {
        return RedCtx{ m: modulus, kind: kind };
    }

    pub static fn fromName(modulus: BigUint, name: string?): RedCtx {
        if (n := name) {
            if (std.mem.eql(u8, n, "k256")) return RedCtx.init(modulus, .K256);
            if (std.mem.eql(u8, n, "p25519")) return RedCtx.init(modulus, .P25519);
            if (std.mem.eql(u8, n, "p192")) return RedCtx.init(modulus, .P192);
            if (std.mem.eql(u8, n, "p224")) return RedCtx.init(modulus, .P224);
            if (std.mem.eql(u8, n, "p256")) return RedCtx.init(modulus, .P256);
            if (std.mem.eql(u8, n, "p384")) return RedCtx.init(modulus, .P384);
            if (std.mem.eql(u8, n, "p521")) return RedCtx.init(modulus, .P521);
        }
        return RedCtx.init(modulus, .General);
    }

    pub fn reduce(v: BigUint): BigUint {
        if (v.lt(_.m)) return v;
        return v.mod(_.m);
    }

    pub fn reduceWide(w: BigUintWide): BigUint {
        switch (_.kind) {
            .K256 => return reduceK256(w, _.m),
            .P25519 => return reduceP25519(w, _.m),
            .P521 => return reduceP521(w, _.m),
            else => return BigUint.modWide(w, _.m),
        }
    }

    pub fn add(a: BigUint, b: BigUint): BigUint {
        return a.modAdd(b, _.m);
    }

    pub fn sub(a: BigUint, b: BigUint): BigUint {
        return a.modSub(b, _.m);
    }

    pub fn neg(a: BigUint): BigUint {
        return a.modNeg(_.m);
    }

    pub fn mul(a: BigUint, b: BigUint): BigUint {
        return _.reduceWide(a.mulWide(b));
    }

    pub fn sqr(a: BigUint): BigUint {
        return _.reduceWide(a.sqrWide());
    }

    pub fn pow(a: BigUint, exp: BigUint): BigUint {
        if (_.m.isOne()) return BigUint.zero();
        let result = BigUint.one();
        let base = _.reduce(a);
        const bits = exp.bitLength();
        for (i of 0..bits) {
            if (exp.getBit(i) == 1) {
                result = _.mul(result, base);
            }
            base = _.sqr(base);
        }
        return result;
    }

    pub fn inv(a: BigUint): BigUint! {
        return a.modInv(_.m);
    }

    pub fn sqrt(a: BigUint): BigUint? {
        return a.modSqrt(_.m);
    }
}

// Fast reduction modulo secp256k1 prime p = 2^256 - 2^32 - 977
fn reduceK256(w: BigUintWide, p: BigUint): BigUint {
    // Check if upper limbs beyond 512 bits are nonzero; fallback if so
    for (i of 8..WIDE_LIMBS) {
        if (w.limbs[i] != 0) return BigUint.modWide(w, p);
    }
    const K: u128 = 0x1000003D1; // 2^32 + 977
    let acc: [6]u64 = [0; 6];
    let carry: u128 = 0;
    for (i of 0..4) {
        const sum: u128 = @as(u128, w.limbs[i]) + @as(u128, w.limbs[i + 4]) * K + carry;
        acc[i] = @truncate(sum);
        carry = sum >> 64;
    }
    acc[4] = @truncate(carry);
    acc[5] = @truncate(carry >> 64);

    // Fold acc[4..6] back into acc[0..4]
    let hi: u128 = (@as(u128, acc[5]) << 64) | @as(u128, acc[4]);
    let prod: u128 = hi * K;
    let lo_c: u128 = @as(u128, acc[0]) + (prod & 0xFFFFFFFFFFFFFFFF);
    acc[0] = @truncate(lo_c);
    let c2: u128 = (lo_c >> 64) + (prod >> 64);
    for (i of 1..4) {
        const s: u128 = @as(u128, acc[i]) + c2;
        acc[i] = @truncate(s);
        c2 = s >> 64;
    }

    let res = BigUint.zero();
    for (i of 0..4) {
        res.limbs[i] = acc[i];
    }
    if (c2 != 0) {
        res = res.add(BigUint.fromU64(@as(u64, @truncate(c2 * K))));
    }
    while (res.ge(p)) {
        res = res.sub(p);
    }
    return res;
}

// Fast reduction modulo Curve25519 / Ed25519 prime p = 2^255 - 19
fn reduceP25519(w: BigUintWide, p: BigUint): BigUint {
    for (i of 8..WIDE_LIMBS) {
        if (w.limbs[i] != 0) return BigUint.modWide(w, p);
    }
    // Split at bit 256 first: 2^256 == 38 (mod 2^255 - 19)
    let acc: [5]u64 = [0; 5];
    let carry: u128 = 0;
    for (i of 0..4) {
        const sum: u128 = @as(u128, w.limbs[i]) + @as(u128, w.limbs[i + 4]) * 38 + carry;
        acc[i] = @truncate(sum);
        carry = sum >> 64;
    }
    acc[4] = @truncate(carry);

    // Fold top bits (bit 255 and above): 2^255 == 19 (mod p)
    const top_bits: u128 = (@as(u128, acc[4]) << 1) | @as(u128, acc[3] >> 63);
    acc[3] &= 0x7FFFFFFFFFFFFFFF;
    let c: u128 = top_bits * 19;
    for (i of 0..4) {
        const s: u128 = @as(u128, acc[i]) + c;
        acc[i] = @truncate(s);
        c = s >> 64;
    }
    // Second fold in case bit 255 overflowed
    const top2: u64 = (acc[3] >> 63) + @as(u64, @truncate(c << 1));
    acc[3] &= 0x7FFFFFFFFFFFFFFF;
    let res = BigUint.zero();
    for (i of 0..4) {
        res.limbs[i] = acc[i];
    }
    if (top2 != 0) {
        res = res.addU64(top2 * 19);
    }
    while (res.ge(p)) {
        res = res.sub(p);
    }
    return res;
}

// Fast reduction modulo NIST P-521 Mersenne prime p = 2^521 - 1
fn reduceP521(w: BigUintWide, p: BigUint): BigUint {
    for (i of 18..WIDE_LIMBS) {
        if (w.limbs[i] != 0) return BigUint.modWide(w, p);
    }
    // Extract low 521 bits (limbs 0..7 + low 9 bits of limb 8)
    let lo = BigUint.zero();
    for (i of 0..8) {
        lo.limbs[i] = w.limbs[i];
    }
    lo.limbs[8] = w.limbs[8] & 0x1FF;

    // Extract high bits starting at bit 521 (shift right by 521 = 8*64 + 9)
    let hi = BigUint.zero();
    for (i of 0..9) {
        const src = i + 8;
        let v: u64 = w.limbs[src] >> 9;
        if (src + 1 < WIDE_LIMBS) {
            v |= w.limbs[src + 1] << 55;
        }
        hi.limbs[i] = v;
    }

    let res = lo.add(hi);
    // Fold any bits above 521 again
    const overflow = res.shr(521);
    if (!overflow.isZero()) {
        res.limbs[8] &= 0x1FF;
        res.limbs[9] = 0;
        res = res.add(overflow);
    }
    while (res.ge(p)) {
        res = res.sub(p);
    }
    return res;
}

fn hexCharToNibble(c: u8): u8? {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return null;
}
