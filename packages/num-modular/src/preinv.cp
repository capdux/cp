// Pre-computing modular inverse of an odd divisor for fast exact divisibility checks.
// Ported 1:1 from crates.io/num-modular@0.7.0 (`src/preinv.rs`).

import { extendU8, mergeU8, splitU8, wmulU8, extendU16, mergeU16, splitU16, wmulU16, extendU32, mergeU32, splitU32, wmulU32, extendU64, mergeU64, splitU64, wmulU64 } from "./word.cp";
import { invmU16, invmU32, invmU64, invmU128 } from "./prim.cp";

/// Precomputed modular inverse and quotient limit for odd `u8` divisors.
pub struct PreModInvU8 {
    d_inv: u8;
    q_lim: u8;

    /// Constructs from raw `(d_inv, q_lim)`.
    pub static fn new(d_inv: u8, q_lim: u8): PreModInvU8 {
        return PreModInvU8 { d_inv: d_inv, q_lim: q_lim };
    }

    /// Computes `PreModInvU8` from an odd divisor `v`.
    pub static fn from(v: u8): PreModInvU8 {
        const d_inv = @as(u8, @truncate(invmU16(extendU8(v), mergeU8(0, 1)).?));
        const q_lim = @as(u8, 0xFF) / v;
        return PreModInvU8 { d_inv: d_inv, q_lim: q_lim };
    }

    /// Fast single-word exact division `n / d` if `d` divides `n`, else `null`.
    pub fn divExact(n: u8): u8? {
        const q = n *% _.d_inv;
        return if (q <= _.q_lim) q else null;
    }

    /// Fast double-word (`u16`) exact division `n / d` using GNU factor's algorithm.
    pub fn divExactDouble(n: u16, d: u8): u16? {
        const sp = splitU8(n);
        const q0 = sp.lo *% _.d_inv;
        const nr0 = splitU8(wmulU8(q0, d)).hi;
        if (nr0 > sp.hi) { return null; }
        const nr1 = sp.hi - nr0;
        const q1 = nr1 *% _.d_inv;
        if (q1 > _.q_lim) { return null; }
        return mergeU8(q0, q1);
    }

    /// In-place single-word exact division.
    pub fn divExactAssign(target: *u8): bool {
        if (q := _.divExact(target.*)) {
            target.* = q;
            return true;
        }
        return false;
    }
}

/// Precomputed modular inverse and quotient limit for odd `u16` divisors.
pub struct PreModInvU16 {
    d_inv: u16;
    q_lim: u16;

    pub static fn new(d_inv: u16, q_lim: u16): PreModInvU16 {
        return PreModInvU16 { d_inv: d_inv, q_lim: q_lim };
    }

    pub static fn from(v: u16): PreModInvU16 {
        const d_inv = @as(u16, @truncate(invmU32(extendU16(v), mergeU16(0, 1)).?));
        const q_lim = @as(u16, 0xFFFF) / v;
        return PreModInvU16 { d_inv: d_inv, q_lim: q_lim };
    }

    pub fn divExact(n: u16): u16? {
        const q = n *% _.d_inv;
        return if (q <= _.q_lim) q else null;
    }

    pub fn divExactDouble(n: u32, d: u16): u32? {
        const sp = splitU16(n);
        const q0 = sp.lo *% _.d_inv;
        const nr0 = splitU16(wmulU16(q0, d)).hi;
        if (nr0 > sp.hi) { return null; }
        const nr1 = sp.hi - nr0;
        const q1 = nr1 *% _.d_inv;
        if (q1 > _.q_lim) { return null; }
        return mergeU16(q0, q1);
    }

    pub fn divExactAssign(target: *u16): bool {
        if (q := _.divExact(target.*)) {
            target.* = q;
            return true;
        }
        return false;
    }
}

/// Precomputed modular inverse and quotient limit for odd `u32` divisors.
pub struct PreModInvU32 {
    d_inv: u32;
    q_lim: u32;

    pub static fn new(d_inv: u32, q_lim: u32): PreModInvU32 {
        return PreModInvU32 { d_inv: d_inv, q_lim: q_lim };
    }

    pub static fn from(v: u32): PreModInvU32 {
        const d_inv = @as(u32, @truncate(invmU64(extendU32(v), mergeU32(0, 1)).?));
        const q_lim = @as(u32, 0xFFFF_FFFF) / v;
        return PreModInvU32 { d_inv: d_inv, q_lim: q_lim };
    }

    pub fn divExact(n: u32): u32? {
        const q = n *% _.d_inv;
        return if (q <= _.q_lim) q else null;
    }

    pub fn divExactDouble(n: u64, d: u32): u64? {
        const sp = splitU32(n);
        const q0 = sp.lo *% _.d_inv;
        const nr0 = splitU32(wmulU32(q0, d)).hi;
        if (nr0 > sp.hi) { return null; }
        const nr1 = sp.hi - nr0;
        const q1 = nr1 *% _.d_inv;
        if (q1 > _.q_lim) { return null; }
        return mergeU32(q0, q1);
    }

    pub fn divExactAssign(target: *u32): bool {
        if (q := _.divExact(target.*)) {
            target.* = q;
            return true;
        }
        return false;
    }
}

/// Precomputed modular inverse and quotient limit for odd `u64` divisors.
pub struct PreModInvU64 {
    d_inv: u64;
    q_lim: u64;

    pub static fn new(d_inv: u64, q_lim: u64): PreModInvU64 {
        return PreModInvU64 { d_inv: d_inv, q_lim: q_lim };
    }

    pub static fn from(v: u64): PreModInvU64 {
        const d_inv = @as(u64, @truncate(invmU128(extendU64(v), mergeU64(0, 1)).?));
        const q_lim = @as(u64, 0xFFFF_FFFF_FFFF_FFFF) / v;
        return PreModInvU64 { d_inv: d_inv, q_lim: q_lim };
    }

    pub fn divExact(n: u64): u64? {
        const q = n *% _.d_inv;
        return if (q <= _.q_lim) q else null;
    }

    pub fn divExactDouble(n: u128, d: u64): u128? {
        const sp = splitU64(n);
        const q0 = sp.lo *% _.d_inv;
        const nr0 = splitU64(wmulU64(q0, d)).hi;
        if (nr0 > sp.hi) { return null; }
        const nr1 = sp.hi - nr0;
        const q1 = nr1 *% _.d_inv;
        if (q1 > _.q_lim) { return null; }
        return mergeU64(q0, q1);
    }

    pub fn divExactAssign(target: *u64): bool {
        if (q := _.divExact(target.*)) {
            target.* = q;
            return true;
        }
        return false;
    }
}
