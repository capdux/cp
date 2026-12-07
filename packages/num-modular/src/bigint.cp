// Arbitrary-precision unsigned & signed modular arithmetic (`BigUint` / `BigInt`).
// Ported 1:1 from crates.io/num-modular@0.7.0 (`src/bigint.rs`).

const std = @import("std");

/// Quotient and remainder pair for `BigUint` division.
pub struct BigDivRem {
    q: BigUint;
    r: BigUint;

    pub fn deinit(*_) {
        _.q.deinit();
        _.r.deinit();
    }
}

/// Pure-CP little-endian 64-bit limb arbitrary-precision unsigned integer.
pub struct BigUint {
    alloc: std.mem.Allocator;
    limbs: std.ArrayList(u64);

    /// Creates a `BigUint` equal to 0.
    pub static fn zero(alloc: std.mem.Allocator): BigUint {
        return BigUint { alloc: alloc, limbs: std.ArrayList(u64).empty };
    }

    /// Creates a `BigUint` from a `u64`.
    pub static fn fromU64(alloc: std.mem.Allocator, v: u64): BigUint! {
        let out = BigUint.zero(alloc);
        if (v != 0) {
            try out.limbs.append(alloc, v);
        }
        return out;
    }

    /// Clones this `BigUint`.
    pub fn clone(): BigUint! {
        let out = BigUint.zero(_.alloc);
        try out.limbs.appendSlice(_.alloc, _.limbs.items);
        return out;
    }

    /// Releases heap memory.
    pub fn deinit(*_) {
        _.limbs.deinit(_.alloc);
    }

    fn normalize(*_) {
        while (_.limbs.items.len > 0 && _.limbs.items[_.limbs.items.len - 1] == 0) {
            * = _.limbs.pop();
        }
    }

    pub fn isZero(): bool { return _.limbs.items.len == 0; }
    pub fn isOne(): bool { return _.limbs.items.len == 1 && _.limbs.items[0] == 1; }
    pub fn isEven(): bool { return _.limbs.items.len == 0 || (_.limbs.items[0] & 1) == 0; }

    /// Returns the number of significant bits.
    pub fn bitLen(): usize {
        if (_.limbs.items.len == 0) { return 0; }
        const top = _.limbs.items[_.limbs.items.len - 1];
        return (_.limbs.items.len - 1) * 64 + (64 - @as(usize, @clz(top)));
    }

    /// Returns the number of trailing zero bits, or `null` if zero.
    pub fn trailingZeros(): usize? {
        if (_.limbs.items.len == 0) { return null; }
        let idx: usize = 0;
        while (idx < _.limbs.items.len) {
            if (_.limbs.items[idx] != 0) {
                return idx * 64 + @as(usize, @ctz(_.limbs.items[idx]));
            }
            idx += 1;
        }
        return null;
    }

    /// Returns the bit at position `bit_idx` (0 or 1).
    pub fn getBit(bit_idx: usize): u1 {
        const limb_idx = bit_idx / 64;
        if (limb_idx >= _.limbs.items.len) { return 0; }
        const sh = @as(u6, @intCast(bit_idx % 64));
        return @as(u1, @truncate(_.limbs.items[limb_idx] >> sh));
    }

    /// Sets the bit at position `bit_idx` to 1.
    pub fn setBit(*_, bit_idx: usize)! {
        const limb_idx = bit_idx / 64;
        while (_.limbs.items.len <= limb_idx) {
            try _.limbs.append(_.alloc, 0);
        }
        const sh = @as(u6, @intCast(bit_idx % 64));
        _.limbs.items[limb_idx] |= (@as(u64, 1) << sh);
    }

    /// Ordering comparison: -1 if `<`, 0 if `==`, 1 if `>`.
    pub fn cmp(rhs: BigUint): i8 {
        if (_.limbs.items.len < rhs.limbs.items.len) { return -1; }
        if (_.limbs.items.len > rhs.limbs.items.len) { return 1; }
        let idx = _.limbs.items.len;
        while (idx > 0) {
            idx -= 1;
            if (_.limbs.items[idx] < rhs.limbs.items[idx]) { return -1; }
            if (_.limbs.items[idx] > rhs.limbs.items[idx]) { return 1; }
        }
        return 0;
    }

    pub fn eql(rhs: BigUint): bool { return _.cmp(rhs) == 0; }

    /// Unsigned addition `self + rhs`.
    pub fn add(rhs: BigUint): BigUint! {
        const max_len = if (_.limbs.items.len > rhs.limbs.items.len) _.limbs.items.len else rhs.limbs.items.len;
        let out = BigUint.zero(_.alloc);
        errdefer out.deinit();
        let carry: u128 = 0;
        let idx: usize = 0;
        while (idx < max_len) {
            const a: u128 = if (idx < _.limbs.items.len) @as(u128, _.limbs.items[idx]) else 0;
            const b: u128 = if (idx < rhs.limbs.items.len) @as(u128, rhs.limbs.items[idx]) else 0;
            const sum = a + b + carry;
            try out.limbs.append(_.alloc, @as(u64, @truncate(sum)));
            carry = sum >> 64;
            idx += 1;
        }
        if (carry > 0) {
            try out.limbs.append(_.alloc, @as(u64, @truncate(carry)));
        }
        out.normalize();
        return out;
    }

    /// Unsigned subtraction `self - rhs` (requires `self >= rhs`).
    pub fn sub(rhs: BigUint): BigUint! {
        let out = BigUint.zero(_.alloc);
        errdefer out.deinit();
        let borrow: u128 = 0;
        let idx: usize = 0;
        while (idx < _.limbs.items.len) {
            const a: u128 = @as(u128, _.limbs.items[idx]);
            const b: u128 = (if (idx < rhs.limbs.items.len) @as(u128, rhs.limbs.items[idx]) else 0) + borrow;
            if (a >= b) {
                try out.limbs.append(_.alloc, @as(u64, @truncate(a - b)));
                borrow = 0;
            } else {
                const diff = (@as(u128, 1) << 64) + a - b;
                try out.limbs.append(_.alloc, @as(u64, @truncate(diff)));
                borrow = 1;
            }
            idx += 1;
        }
        out.normalize();
        return out;
    }

    /// Schoolbook multiplication `self * rhs`.
    pub fn mul(rhs: BigUint): BigUint! {
        if (_.isZero() || rhs.isZero()) {
            return BigUint.zero(_.alloc);
        }
        let out = BigUint.zero(_.alloc);
        errdefer out.deinit();
        try out.limbs.appendNTimes(_.alloc, 0, _.limbs.items.len + rhs.limbs.items.len);
        let a_idx: usize = 0;
        while (a_idx < _.limbs.items.len) {
            let carry: u128 = 0;
            let b_idx: usize = 0;
            while (b_idx < rhs.limbs.items.len) {
                const cur = @as(u128, out.limbs.items[a_idx + b_idx])
                    + @as(u128, _.limbs.items[a_idx]) * @as(u128, rhs.limbs.items[b_idx])
                    + carry;
                out.limbs.items[a_idx + b_idx] = @as(u64, @truncate(cur));
                carry = cur >> 64;
                b_idx += 1;
            }
            out.limbs.items[a_idx + rhs.limbs.items.len] = @as(u64, @truncate(carry));
            a_idx += 1;
        }
        out.normalize();
        return out;
    }

    /// Left shift by 1 bit.
    pub fn shl1(): BigUint! {
        let out = BigUint.zero(_.alloc);
        errdefer out.deinit();
        let carry: u64 = 0;
        for (limb of _.limbs.items) {
            try out.limbs.append(_.alloc, (limb << 1) | carry);
            carry = limb >> 63;
        }
        if (carry != 0) {
            try out.limbs.append(_.alloc, carry);
        }
        return out;
    }

    /// Right shift by `bits` bits.
    pub fn shr(bits: usize): BigUint! {
        const limb_shift = bits / 64;
        if (limb_shift >= _.limbs.items.len) {
            return BigUint.zero(_.alloc);
        }
        const bit_shift = bits % 64;
        let out = BigUint.zero(_.alloc);
        errdefer out.deinit();
        let idx = limb_shift;
        while (idx < _.limbs.items.len) {
            let v = _.limbs.items[idx];
            if (bit_shift != 0) {
                v >>= @as(u6, @intCast(bit_shift));
                if (idx + 1 < _.limbs.items.len) {
                    v |= _.limbs.items[idx + 1] << @as(u6, @intCast(64 - bit_shift));
                }
            }
            try out.limbs.append(_.alloc, v);
            idx += 1;
        }
        out.normalize();
        return out;
    }

    /// Binary long division returning `(quotient, remainder)`.
    pub fn divRem(d: BigUint): BigDivRem! {
        if (_.cmp(d) < 0) {
            return BigDivRem { q: BigUint.zero(_.alloc), r: try _.clone() };
        }
        let q = BigUint.zero(_.alloc);
        errdefer q.deinit();
        let r = BigUint.zero(_.alloc);
        errdefer r.deinit();

        let bit = _.bitLen();
        while (bit > 0) {
            bit -= 1;
            let r_shifted = try r.shl1();
            r.deinit();
            r = r_shifted;
            if (_.getBit(bit) == 1) {
                if (r.limbs.items.len == 0) {
                    try r.limbs.append(_.alloc, 1);
                } else {
                    r.limbs.items[0] |= 1;
                }
            }
            if (r.cmp(d) >= 0) {
                let r_next = try r.sub(d);
                r.deinit();
                r = r_next;
                try q.setBit(bit);
            }
        }
        q.normalize();
        r.normalize();
        return BigDivRem { q: q, r: r };
    }

    /// Remainder `self % m`.
    pub fn rem(m: BigUint): BigUint! {
        let qr = try _.divRem(m);
        qr.q.deinit();
        return qr.r;
    }

    // ---- ModularCoreOps / ModularUnaryOps / ModularPow / ModularSymbols ----

    /// `(self + rhs) % m`.
    pub fn addm(rhs: BigUint, m: BigUint): BigUint! {
        let sum = try _.add(rhs);
        defer sum.deinit();
        return try sum.rem(m);
    }

    /// `(self - rhs) % m` normalized to `[0, m)`.
    pub fn subm(rhs: BigUint, m: BigUint): BigUint! {
        let a = try _.rem(m);
        defer a.deinit();
        let b = try rhs.rem(m);
        defer b.deinit();
        if (a.cmp(b) >= 0) {
            return try a.sub(b);
        }
        let diff = try b.sub(a);
        defer diff.deinit();
        return try m.sub(diff);
    }

    /// `(self * rhs) % m`.
    pub fn mulm(rhs: BigUint, m: BigUint): BigUint! {
        let a = try _.rem(m);
        defer a.deinit();
        let b = try rhs.rem(m);
        defer b.deinit();
        let prod = try a.mul(b);
        defer prod.deinit();
        return try prod.rem(m);
    }

    /// `(-self) % m` normalized to `[0, m)`.
    pub fn negm(m: BigUint): BigUint! {
        let x = try _.rem(m);
        if (x.isZero()) {
            return x;
        }
        defer x.deinit();
        return try m.sub(x);
    }

    /// `2 * self % m`.
    pub fn dblm(m: BigUint): BigUint! {
        let x = try _.rem(m);
        defer x.deinit();
        let d = try x.shl1();
        if (d.cmp(m) >= 0) {
            defer d.deinit();
            return try d.sub(m);
        }
        return d;
    }

    /// `(self * self) % m`.
    pub fn sqm(m: BigUint): BigUint! {
        return try _.mulm(BigUint { alloc: _.alloc, limbs: _.limbs }, m);
    }

    /// Modular inverse `self^-1 mod m` via extended Euclidean algorithm, or `null` if not coprime.
    pub fn invm(m: BigUint): (BigUint?)! {
        let last_r = try m.clone();
        defer last_r.deinit();
        let r = if (_.cmp(m) >= 0) try _.rem(m) else try _.clone();
        defer r.deinit();
        let last_t = BigUint.zero(_.alloc);
        errdefer last_t.deinit();
        let t = try BigUint.fromU64(_.alloc, 1);
        defer t.deinit();

        while (!r.isZero()) {
            let qr = try last_r.divRem(r);
            let qt = try qr.q.mulm(t, m);
            let new_t = try last_t.subm(qt, m);
            qt.deinit();
            qr.q.deinit();

            last_r.deinit();
            last_r = r;
            r = qr.r;

            last_t.deinit();
            last_t = t;
            t = new_t;
        }

        if (!last_r.isOne()) {
            last_t.deinit();
            return null;
        }
        return last_t;
    }

    /// Modular exponentiation `(self ^ exp) % m`.
    pub fn powm(exp: BigUint, m: BigUint): BigUint! {
        if (m.isOne() || m.isZero()) {
            return BigUint.zero(_.alloc);
        }
        let result = try BigUint.fromU64(_.alloc, 1);
        errdefer result.deinit();
        let base = try _.rem(m);
        defer base.deinit();

        const bits = exp.bitLen();
        let bit_idx: usize = 0;
        while (bit_idx < bits) {
            if (exp.getBit(bit_idx) == 1) {
                let next_res = try result.mulm(base, m);
                result.deinit();
                result = next_res;
            }
            let next_base = try base.mulm(base, m);
            base.deinit();
            base = next_base;
            bit_idx += 1;
        }
        return result;
    }

    /// Checked Jacobi symbol `(self | n)` for arbitrary-precision odd `n`.
    pub fn checkedJacobi(n_in: BigUint): (i8?)! {
        if (n_in.isEven()) { return null; }
        if (_.isZero()) { return if (n_in.isOne()) 1 else 0; }
        if (_.isOne()) { return 1; }

        let a = try _.rem(n_in);
        defer a.deinit();
        let n = try n_in.clone();
        defer n.deinit();
        let t: i8 = 1;

        while (!a.isZero()) {
            while (a.isEven()) {
                let next_a = try a.shr(1);
                a.deinit();
                a = next_a;
                const n8 = if (n.limbs.items.len > 0) (n.limbs.items[0] & 7) else 0;
                if (n8 == 3 || n8 == 5) { t = -t; }
            }
            const tmp = a;
            a = n;
            n = tmp;
            const a4 = if (a.limbs.items.len > 0) (a.limbs.items[0] & 3) else 0;
            const n4 = if (n.limbs.items.len > 0) (n.limbs.items[0] & 3) else 0;
            if (a4 == 3 && n4 == 3) { t = -t; }
            let next_a2 = try a.rem(n);
            a.deinit();
            a = next_a2;
        }
        return if (n.isOne()) t else 0;
    }
}
