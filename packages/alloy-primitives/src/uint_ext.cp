// Extended unsigned integer operations for U256, U160, U512 (modular exponentiation, modular inverse,
// integer roots, radix formatting, bit rotations, Borsh/JSON, and ruint-compatible helpers)
const std = @import("std");
import { AlloyErr, Ordering } from "./errors.cp";
import { U256, U160, U512, U256DivRem } from "./uint256.cp";

// Ceiling division: ceil(a / b)
pub fn u256DivCeil(a: U256, b: U256): !U256 {
    const dr = a.divRem(b)?;
    if (dr.remainder.isZero()) {
        return dr.quotient;
    }
    return dr.quotient.checkedAdd(U256.ONE) orelse AlloyErr.Overflow;
}

// Overflow-free midpoint: floor((a + b) / 2)
pub fn u256Midpoint(a: U256, b: U256): U256 {
    const and_v = a.bitAnd(b);
    const xor_v = a.bitXor(b);
    return and_v.wrappingAdd(xor_v.shr(1));
}

// Absolute difference |a - b|
pub fn u256AbsDiff(a: U256, b: U256): U256 {
    if (a.ge(b)) {
        return a.wrappingSub(b);
    }
    return b.wrappingSub(a);
}

// Clamp v into [lo, hi]
pub fn u256Clamp(v: U256, lo: U256, hi: U256): U256 {
    if (v.lt(lo)) { return lo; }
    if (v.gt(hi)) { return hi; }
    return v;
}

// Power-of-two checks and logarithms
pub fn u256IsPowerOfTwo(v: U256): bool {
    return !v.isZero() && v.countOnes() == 1;
}

pub fn u256NextPowerOfTwo(v: U256): U256? {
    if (v.isZero() || v.isOne()) {
        return U256.ONE;
    }
    if (u256IsPowerOfTwo(v)) {
        return v;
    }
    const bl = v.bitLen();
    if (bl >= 256) {
        return null;
    }
    return U256.ONE.shl(bl);
}

pub fn u256Log2(v: U256): !usize {
    if (v.isZero()) {
        return AlloyErr.Underflow;
    }
    return v.bitLen() - 1;
}

pub fn u256Log10(v: U256): !usize {
    if (v.isZero()) {
        return AlloyErr.Underflow;
    }
    let count: usize = 0;
    let cur = v;
    const ten = U256.fromU64(10);
    while (cur.ge(ten)) {
        cur = (cur.divRem(ten) catch unreachable).quotient;
        count += 1;
    }
    return count;
}

// Least common multiple: (a / gcd(a, b)) * b
pub fn u256CheckedLcm(a: U256, b: U256): U256? {
    if (a.isZero() || b.isZero()) {
        return U256.ZERO;
    }
    const g = a.gcd(b);
    const q = (a.divRem(g) catch return null).quotient;
    return q.checkedMul(b);
}

// Modular exponentiation: (base ^ exp) mod modulus via square-and-multiply with 512-bit mulMod
pub fn u256PowMod(base: U256, exp: U256, modulus: U256): !U256 {
    if (modulus.isZero()) {
        return AlloyErr.DivisionByZero;
    }
    if (modulus.isOne()) {
        return U256.ZERO;
    }
    let result = U256.ONE;
    const dr_b = base.divRem(modulus)?;
    let b = dr_b.remainder;
    let e = exp;
    while (!e.isZero()) {
        if (e.isOdd()) {
            result = result.mulMod(b, modulus)?;
        }
        e = e.shr(1);
        if (!e.isZero()) {
            b = b.mulMod(b, modulus)?;
        }
    }
    return result;
}

// Modular multiplicative inverse: find x in [0, m) such that (a * x) mod m == 1
// Returns null if gcd(a, m) != 1 or m <= 1
pub fn u256InvMod(a: U256, modulus: U256): U256? {
    if (modulus.isZero() || modulus.isOne()) {
        return null;
    }
    let r0 = modulus;
    let r1 = (a.divRem(modulus) catch return null).remainder;
    if (r1.isZero()) {
        return null;
    }
    let t0 = U256.ZERO;
    let t1 = U256.ONE;
    let t0_neg = false;
    let t1_neg = false;

    while (!r1.isZero()) {
        const dr = r0.divRem(r1) catch return null;
        const q = dr.quotient;
        const r_next = dr.remainder;

        // Compute t_next = t0 - q * t1 (tracked with sign)
        const qt1 = q.wrappingMul(t1);
        let t_next = U256.ZERO;
        let t_next_neg = false;
        if (t0_neg == t1_neg) {
            // Same sign: subtract magnitudes
            if (t0.ge(qt1)) {
                t_next = t0.wrappingSub(qt1);
                t_next_neg = t0_neg;
            } else {
                t_next = qt1.wrappingSub(t0);
                t_next_neg = !t0_neg;
            }
        } else {
            // Opposite sign: add magnitudes
            t_next = t0.wrappingAdd(qt1);
            t_next_neg = t0_neg;
        }

        r0 = r1;
        r1 = r_next;
        t0 = t1;
        t0_neg = t1_neg;
        t1 = t_next;
        t1_neg = t_next_neg;
    }

    if (!r0.isOne()) {
        return null;
    }
    const reduced = (t0.divRem(modulus) catch return null).remainder;
    if (t0_neg && !reduced.isZero()) {
        return modulus.wrappingSub(reduced);
    }
    return reduced;
}

// Bitwise rotation and reversal for U256
pub fn u256RotateLeft(v: U256, shift: usize): U256 {
    const s = shift % 256;
    if (s == 0) { return v; }
    return v.shl(s).bitOr(v.shr(256 - s));
}

pub fn u256RotateRight(v: U256, shift: usize): U256 {
    const s = shift % 256;
    if (s == 0) { return v; }
    return v.shr(s).bitOr(v.shl(256 - s));
}

pub fn u256SwapBytes(v: U256): U256 {
    const be = v.toBeBytes();
    let rev: [32]u8 = [0; 32];
    let i: usize = 0;
    while (i < 32) {
        rev[i] = be[31 - i];
        i += 1;
    }
    return U256.fromBeBytes(rev);
}

pub fn u256ReverseBits(v: U256): U256 {
    const be = v.toBeBytes();
    let rev: [32]u8 = [0; 32];
    let i: usize = 0;
    while (i < 32) {
        rev[i] = @bitReverse(be[31 - i]);
        i += 1;
    }
    return U256.fromBeBytes(rev);
}

// Arbitrary radix string formatting (radix 2..=36)
pub fn u256ToRadixString(alloc: std.mem.Allocator, v: U256, radix: u8): ![]u8 {
    if (radix < 2 || radix > 36) {
        return AlloyErr.InvalidDigit;
    }
    if (v.isZero()) {
        let z = unsafe { alloc.alloc(u8, 1) }?;
        z[0] = '0';
        return z;
    }
    const alphabet = "0123456789abcdefghijklmnopqrstuvwxyz";
    let buf: [260]u8 = [0; 260];
    let pos: usize = 260;
    let cur = v;
    const base = U256.fromU64(radix as u64);
    while (!cur.isZero()) {
        const dr = cur.divRem(base) catch unreachable;
        pos -= 1;
        buf[pos] = alphabet[dr.remainder.limbs[0] as usize];
        cur = dr.quotient;
    }
    let out = unsafe { alloc.alloc(u8, 260 - pos) }?;
    @memcpy(out, buf[pos..260]);
    return out;
}

// Borsh & JSON serialization for U256
pub fn u256BorshEncode(v: U256): [32]u8 {
    return v.toLeBytes();
}

pub fn u256BorshDecode(input: []const u8): !U256 {
    if (input.len < 32) {
        return AlloyErr.BorshUnexpectedEof;
    }
    let arr: [32]u8 = [0; 32];
    @memcpy(&arr, input[0..32]);
    return U256.fromLeBytes(arr);
}

pub fn u256ToJsonHex(alloc: std.mem.Allocator, v: U256): ![]u8 {
    const h = v.toHexString(alloc)?;
    defer { unsafe { alloc.free(h); } }
    let out = unsafe { alloc.alloc(u8, h.len + 2) }?;
    out[0] = '"';
    @memcpy(out[1..(1 + h.len)], h);
    out[1 + h.len] = '"';
    return out;
}

pub fn u256FromJson(json_str: string): !U256 {
    if (json_str.len >= 2 && json_str[0] == '"' && json_str[json_str.len - 1] == '"') {
        return U256.fromStr(json_str[1..(json_str.len - 1)]);
    }
    return U256.fromStr(json_str);
}

// Full-precision floor((a * b) / denom) without intermediate 256-bit overflow (Uniswap V3 mulDiv)
pub fn u256MulDiv(a: U256, b: U256, denom: U256): !U256 {
    if (denom.isZero()) {
        return AlloyErr.DivisionByZero;
    }
    const prod = a.wideningMul(b);
    const d512 = U512.fromU256(denom);
    const bits = prod.bitLen();
    if (bits == 0) {
        return U256.ZERO;
    }
    let q = U512.zero();
    let rem = U512.zero();
    let i = bits;
    while (i > 0) {
        i -= 1;
        rem = rem.shl1();
        if (prod.bit(i)) {
            rem.limbs[0] |= 1;
        }
        if (rem.cmp(d512).isGe()) {
            rem = rem.wrappingSub(d512);
            const limb_idx = i / 64;
            const shift: u6 = (i % 64) as u6;
            q.limbs[limb_idx] |= (1 as u64) << shift;
        }
    }
    if ((q.limbs[4] | q.limbs[5] | q.limbs[6] | q.limbs[7]) != 0) {
        return AlloyErr.Overflow;
    }
    return q.lowU256();
}

// Ceiling variant: ceil((a * b) / denom)
pub fn u256MulDivCeil(a: U256, b: U256, denom: U256): !U256 {
    const q = u256MulDiv(a, b, denom)?;
    const rem = a.mulMod(b, denom)?;
    if (rem.isZero()) {
        return q;
    }
    return q.checkedAdd(U256.ONE) orelse AlloyErr.Overflow;
}

// U160 extended arithmetic
pub fn u160CheckedAdd(a: U160, b: U160): U160? {
    const sum = a.inner.checkedAdd(b.inner) orelse return null;
    return U160.tryFromU256(sum) catch return null;
}

pub fn u160CheckedSub(a: U160, b: U160): U160? {
    const diff = a.inner.checkedSub(b.inner) orelse return null;
    return U160{ inner: diff };
}

pub fn u160CheckedMul(a: U160, b: U160): U160? {
    const prod = a.inner.checkedMul(b.inner) orelse return null;
    return U160.tryFromU256(prod) catch return null;
}

pub fn u160Cmp(a: U160, b: U160): Ordering {
    return a.inner.cmp(b.inner);
}

// U512 big-endian byte conversions
pub fn u512ToBeBytes(v: U512): [64]u8 {
    let out: [64]u8 = [0; 64];
    let i: usize = 0;
    while (i < 8) {
        const limb = v.limbs[7 - i];
        std.mem.writeInt(u64, out[(i * 8)..((i + 1) * 8)][0..8], limb, .big);
        i += 1;
    }
    return out;
}

pub fn u512FromBeBytes(bytes: [64]u8): U512 {
    let out = U512.zero();
    let i: usize = 0;
    while (i < 8) {
        out.limbs[7 - i] = std.mem.readInt(u64, bytes[(i * 8)..((i + 1) * 8)][0..8], .big);
        i += 1;
    }
    return out;
}
