// Bitcoin Core MuHash3072 (`bitcoin_hashes::muhash`) — incremental rolling set hash
// operating in the multiplicative group modulo prime `P = 2^3072 - 1103717`.
// Supports O(1) order-independent `insert`, `remove`, `combine`, and `finalize() -> Sha256Hash`.

const std = @import("std");
import { Sha256Hash, Sha256Engine } from "./sha256.cp";
import { ctEq32 } from "./cmp.cp";

/// Number of 64-bit limbs in a 3072-bit integer (`48 * 64 = 3072`).
pub const MUHASH_LIMBS: usize = 48;
/// Byte length of a 3072-bit element (`48 * 8 = 384`).
pub const MUHASH_BYTES: usize = 384;
/// Reduction constant `C = 1103717` such that `P = 2^3072 - C` is a 3072-bit safe prime.
pub const MUHASH_REDUCTION_C: u64 = 1103717;

/// 3072-bit unsigned integer modulo `2^3072 - 1103717` (little-endian 64-bit limbs).
pub struct Num3072 {
    pub limbs: [MUHASH_LIMBS]u64,

    pub static fn one(): Num3072 {
        let limbs: [MUHASH_LIMBS]u64 = undefined;
        @memset(&limbs, 0);
        limbs[0] = 1;
        return Num3072{ .limbs = limbs };
    }

    pub static fn zero(): Num3072 {
        let limbs: [MUHASH_LIMBS]u64 = undefined;
        @memset(&limbs, 0);
        return Num3072{ .limbs = limbs };
    }

    /// Deserializes a 384-byte little-endian array into a `Num3072`.
    pub static fn fromBytes(buf: *const [MUHASH_BYTES]u8): Num3072 {
        let limbs: [MUHASH_LIMBS]u64 = undefined;
        for (i of 0..MUHASH_LIMBS) {
            const off = i * 8;
            limbs[i] = @as(u64, buf[off])
                | (@as(u64, buf[off + 1]) << 8)
                | (@as(u64, buf[off + 2]) << 16)
                | (@as(u64, buf[off + 3]) << 24)
                | (@as(u64, buf[off + 4]) << 32)
                | (@as(u64, buf[off + 5]) << 40)
                | (@as(u64, buf[off + 6]) << 48)
                | (@as(u64, buf[off + 7]) << 56);
        }
        let n = Num3072{ .limbs = limbs };
        if (n.isOverflow()) {
            n.fullReduce();
        }
        return n;
    }

    /// Serializes this `Num3072` into a 384-byte little-endian array.
    pub fn toBytes(): [MUHASH_BYTES]u8 {
        let copy = Num3072{ .limbs = _.limbs };
        if (copy.isOverflow()) {
            copy.fullReduce();
        }
        let out: [MUHASH_BYTES]u8 = undefined;
        for (i of 0..MUHASH_LIMBS) {
            const v = copy.limbs[i];
            const off = i * 8;
            out[off] = @intCast(v & 0xff);
            out[off + 1] = @intCast((v >> 8) & 0xff);
            out[off + 2] = @intCast((v >> 16) & 0xff);
            out[off + 3] = @intCast((v >> 24) & 0xff);
            out[off + 4] = @intCast((v >> 32) & 0xff);
            out[off + 5] = @intCast((v >> 40) & 0xff);
            out[off + 6] = @intCast((v >> 48) & 0xff);
            out[off + 7] = @intCast((v >> 56) & 0xff);
        }
        return out;
    }

    /// Returns true if `limbs >= P = 2^3072 - MUHASH_REDUCTION_C`.
    pub fn isOverflow(): bool {
        if (_.limbs[0] <= std.math.maxInt(u64) - MUHASH_REDUCTION_C) {
            return false;
        }
        for (i of 1..MUHASH_LIMBS) {
            if (_.limbs[i] != std.math.maxInt(u64)) {
                return false;
            }
        }
        return true;
    }

    /// Reduces `self` modulo `P` by adding `MUHASH_REDUCTION_C` when `self >= P`.
    pub fn fullReduce(*_) {
        let carry: u128 = MUHASH_REDUCTION_C;
        for (i of 0..MUHASH_LIMBS) {
            const sum = @as(u128, _.limbs[i]) + carry;
            _.limbs[i] = @intCast(sum & 0xffffffffffffffff);
            carry = sum >> 64;
        }
    }

    /// Multiplies `self` by `other` modulo `P = 2^3072 - 1103717` using schoolbook
    /// 48x48 limb multiplication with fast Crandall reduction (`2^3072 ≡ C mod P`).
    pub fn multiply(*_, other: Num3072) {
        let prod: [MUHASH_LIMBS * 2]u64 = undefined;
        @memset(&prod, 0);

        for (i of 0..MUHASH_LIMBS) {
            let carry: u128 = 0;
            const ai = @as(u128, _.limbs[i]);
            for (j of 0..MUHASH_LIMBS) {
                const cur = ai * @as(u128, other.limbs[j]) + @as(u128, prod[i + j]) + carry;
                prod[i + j] = @intCast(cur & 0xffffffffffffffff);
                carry = cur >> 64;
            }
            prod[i + MUHASH_LIMBS] = @intCast(carry);
        }

        // Fold upper 48 limbs into lower 48 limbs: high * 2^3072 ≡ high * C (mod P)
        let carry: u128 = 0;
        for (i of 0..MUHASH_LIMBS) {
            const sum = @as(u128, prod[i]) + @as(u128, prod[i + MUHASH_LIMBS]) * @as(u128, MUHASH_REDUCTION_C) + carry;
            _.limbs[i] = @intCast(sum & 0xffffffffffffffff);
            carry = sum >> 64;
        }

        // Fold remaining carry * C back into limb 0..
        let c2: u128 = carry * @as(u128, MUHASH_REDUCTION_C);
        for (i of 0..MUHASH_LIMBS) {
            if (c2 == 0) break;
            const sum = @as(u128, _.limbs[i]) + c2;
            _.limbs[i] = @intCast(sum & 0xffffffffffffffff);
            c2 = sum >> 64;
        }
        if (c2 > 0 || _.isOverflow()) {
            let c3: u128 = c2 * @as(u128, MUHASH_REDUCTION_C);
            if (c3 > 0) {
                for (i of 0..MUHASH_LIMBS) {
                    if (c3 == 0) break;
                    const sum = @as(u128, _.limbs[i]) + c3;
                    _.limbs[i] = @intCast(sum & 0xffffffffffffffff);
                    c3 = sum >> 64;
                }
            }
            if (_.isOverflow()) {
                _.fullReduce();
            }
        }
    }

    /// Squares `self` modulo `P`.
    pub fn square(*_) {
        const copy = Num3072{ .limbs = _.limbs };
        _.multiply(copy);
    }

    /// Computes modular multiplicative inverse `self^(P - 2) mod P` via Fermat's Little Theorem.
    /// `P - 2 = 2^3072 - 1103719`.
    pub fn inverse(): Num3072 {
        // Compute exponent limbs for P - 2 = 2^3072 - 1103719
        let exp: [MUHASH_LIMBS]u64 = undefined;
        for (i of 1..MUHASH_LIMBS) {
            exp[i] = std.math.maxInt(u64);
        }
        exp[0] = std.math.maxInt(u64) - (MUHASH_REDUCTION_C + 1);

        let result = Num3072.one();
        let base = Num3072{ .limbs = _.limbs };
        for (i of 0..MUHASH_LIMBS) {
            let word = exp[i];
            for (bit of 0..64) {
                if ((word & 1) == 1) {
                    result.multiply(base);
                }
                base.square();
                word >>= 1;
                * = bit;
            }
        }
        return result;
    }

    pub fn eql(other: Num3072): bool {
        let a = Num3072{ .limbs = _.limbs };
        let b = Num3072{ .limbs = other.limbs };
        if (a.isOverflow()) a.fullReduce();
        if (b.isOverflow()) b.fullReduce();
        for (i of 0..MUHASH_LIMBS) {
            if (a.limbs[i] != b.limbs[i]) return false;
        }
        return true;
    }
}

/// Maps arbitrary element bytes to a 3072-bit group element using SHA-256 counter-mode expansion.
pub fn elementToNum3072(data: []const u8): Num3072 {
    const seed = Sha256Hash.hash(data);
    let expanded: [MUHASH_BYTES]u8 = undefined;
    // 12 blocks * 32 bytes = 384 bytes (3072 bits)
    for (block_idx of 0..12) {
        let eng = Sha256Engine.init();
        eng.input(&seed.bytes);
        eng.inputU32Le(@intCast(block_idx));
        const chunk = eng.finalize();
        @memcpy(expanded[@as(usize, @intCast(block_idx)) * 32 .. (@as(usize, @intCast(block_idx)) + 1) * 32], &chunk.bytes);
    }
    return Num3072.fromBytes(&expanded);
}

/// Incremental rolling set hash (`MuHash3072`) maintaining `(numerator, denominator)` mod P.
/// Insertion multiplies into `numerator`; removal multiplies into `denominator`, deferring
/// modular inversion until `finalize()`.
pub struct MuHash3072 {
    numerator: Num3072,
    denominator: Num3072,

    pub static fn init(): MuHash3072 {
        return MuHash3072{
            .numerator = Num3072.one(),
            .denominator = Num3072.one(),
        };
    }

    /// Inserts an element into the hashed set (order-independent).
    pub fn insert(*_, data: []const u8) {
        const elem = elementToNum3072(data);
        _.numerator.multiply(elem);
    }

    /// Removes an element from the hashed set (order-independent, commutes with `insert`).
    pub fn remove(*_, data: []const u8) {
        const elem = elementToNum3072(data);
        _.denominator.multiply(elem);
    }

    /// Combines another `MuHash3072` accumulator into this one (set union / difference).
    pub fn combine(*_, other: MuHash3072) {
        _.numerator.multiply(other.numerator);
        _.denominator.multiply(other.denominator);
    }

    /// Subtracts another `MuHash3072` accumulator from this one.
    pub fn removeAcc(*_, other: MuHash3072) {
        _.numerator.multiply(other.denominator);
        _.denominator.multiply(other.numerator);
    }

    /// Finalizes the rolling set hash to a 32-byte `Sha256Hash`: `SHA256((num / den) mod P)`.
    pub fn finalize(): Sha256Hash {
        let acc = Num3072{ .limbs = _.numerator.limbs };
        if (!_.denominator.eql(Num3072.one())) {
            const inv = _.denominator.inverse();
            acc.multiply(inv);
        }
        const bytes = acc.toBytes();
        return Sha256Hash.hash(&bytes);
    }
}
