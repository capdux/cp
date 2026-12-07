const std = @import("std");
import { BigInteger } from "./index.cp";
import { LOWPRIMES, DB_USIZE } from "./limbs.cp";

pub struct Classic {
    m: *const BigInteger,

    pub static fn init(m: *const BigInteger): Classic {
        return Classic{ m: m };
    }

    pub fn convert(allocator: std.mem.Allocator, x: *const BigInteger): !BigInteger {
        if (x.neg || x.compareTo(_.m) >= 0) {
            return try x.mod(allocator, _.m);
        }
        return try x.clone(allocator);
    }

    pub fn revert(allocator: std.mem.Allocator, x: *const BigInteger): !BigInteger {
        return try x.clone(allocator);
    }

    pub fn mulTo(allocator: std.mem.Allocator, x: *const BigInteger, y: *const BigInteger): !BigInteger {
        let prod = try x.multiply(allocator, y);
        defer prod.deinit();
        return try prod.mod(allocator, _.m);
    }

    pub fn sqrTo(allocator: std.mem.Allocator, x: *const BigInteger): !BigInteger {
        let sq = try x.square(allocator);
        defer sq.deinit();
        return try sq.mod(allocator, _.m);
    }
}

pub struct Barrett {
    m: *const BigInteger,
    k: usize,
    mu: BigInteger,

    pub static fn init(allocator: std.mem.Allocator, m: *const BigInteger): !Barrett {
        const k = m.limbs.len;
        let one = try BigInteger.fromInt(allocator, 1);
        defer one.deinit();
        let b2k = try one.shiftLeft(allocator, 2 * k * DB_USIZE);
        defer b2k.deinit();
        const mu = try b2k.divide(allocator, m);
        return Barrett{ m: m, k: k, mu: mu };
    }

    pub fn deinit(*_) {
        _.mu.deinit();
    }

    pub fn reduce(allocator: std.mem.Allocator, x: *const BigInteger): !BigInteger {
        if (x.neg || x.compareTo(_.m) < 0) {
            return try x.mod(allocator, _.m);
        }
        let q1 = try x.shiftRight(allocator, (_.k - 1) * DB_USIZE);
        defer q1.deinit();
        let q2 = try q1.multiply(allocator, &_.mu);
        defer q2.deinit();
        let q3 = try q2.shiftRight(allocator, (_.k + 1) * DB_USIZE);
        defer q3.deinit();
        let q3m = try q3.multiply(allocator, _.m);
        defer q3m.deinit();
        let r = try x.subtract(allocator, &q3m);
        while (r.neg) {
            const next = try r.add(allocator, _.m);
            r.deinit();
            r = next;
        }
        while (r.compareTo(_.m) >= 0) {
            const next = try r.subtract(allocator, _.m);
            r.deinit();
            r = next;
        }
        return r;
    }

    pub fn mulTo(allocator: std.mem.Allocator, x: *const BigInteger, y: *const BigInteger): !BigInteger {
        let prod = try x.multiply(allocator, y);
        defer prod.deinit();
        return try _.reduce(allocator, &prod);
    }

    pub fn sqrTo(allocator: std.mem.Allocator, x: *const BigInteger): !BigInteger {
        let sq = try x.square(allocator);
        defer sq.deinit();
        return try _.reduce(allocator, &sq);
    }
}

pub fn modPowImpl(allocator: std.mem.Allocator, base: *const BigInteger, exp: *const BigInteger, m: *const BigInteger): !BigInteger {
    if (m.isZero() || m.neg) return error.InvalidModulus;
    if (exp.neg) {
        let inv = try modInverseImpl(allocator, base, m);
        defer inv.deinit();
        let posExp = try exp.negate(allocator);
        defer posExp.deinit();
        return try modPowImpl(allocator, &inv, &posExp, m);
    }

    let one = try BigInteger.fromInt(allocator, 1);
    if (m.compareTo(&one) == 0) {
        one.deinit();
        return try BigInteger.fromInt(allocator, 0);
    }

    let result = one;
    errdefer result.deinit();
    let curBase = try base.mod(allocator, m);
    defer curBase.deinit();

    const bits = exp.bitLength();
    for (i of 0..bits) {
        if (exp.testBit(i)) {
            let prod = try result.multiply(allocator, &curBase);
            defer prod.deinit();
            const nextRes = try prod.mod(allocator, m);
            result.deinit();
            result = nextRes;
        }
        if (i + 1 < bits) {
            let sq = try curBase.square(allocator);
            defer sq.deinit();
            const nextBase = try sq.mod(allocator, m);
            curBase.deinit();
            curBase = nextBase;
        }
    }
    return result;
}

pub fn modPowIntImpl(allocator: std.mem.Allocator, base: *const BigInteger, e: u64, m: *const BigInteger): !BigInteger {
    let exp = try BigInteger.fromI64(allocator, @intCast(e));
    defer exp.deinit();
    return try modPowImpl(allocator, base, &exp, m);
}

pub fn gcdImpl(allocator: std.mem.Allocator, a: *const BigInteger, b: *const BigInteger): !BigInteger {
    let x = try a.abs(allocator);
    errdefer x.deinit();
    let y = try b.abs(allocator);
    defer y.deinit();

    while (!y.isZero()) {
        const r = try x.remainder(allocator, &y);
        x.deinit();
        x = y;
        y = r;
    }
    return x;
}

pub fn modInverseImpl(allocator: std.mem.Allocator, a: *const BigInteger, m: *const BigInteger): !BigInteger {
    if (m.isZero() || m.neg) return error.InvalidModulus;
    let oldR = try a.mod(allocator, m);
    defer oldR.deinit();
    let r = try m.clone(allocator);
    defer r.deinit();

    let oldS = try BigInteger.fromInt(allocator, 1);
    defer oldS.deinit();
    let s = try BigInteger.fromInt(allocator, 0);
    defer s.deinit();

    while (!r.isZero()) {
        let dr = try oldR.divideAndRemainder(allocator, &r);
        defer dr.quot.deinit();

        oldR.deinit();
        oldR = r;
        r = dr.rem;

        let qS = try dr.quot.multiply(allocator, &s);
        defer qS.deinit();
        let nextS = try oldS.subtract(allocator, &qS);
        oldS.deinit();
        oldS = s;
        s = nextS;
    }

    let one = try BigInteger.fromInt(allocator, 1);
    defer one.deinit();
    if (oldR.compareTo(&one) != 0) {
        return try BigInteger.fromInt(allocator, 0);
    }

    if (oldS.neg) {
        return try oldS.mod(allocator, m);
    }
    return try oldS.clone(allocator);
}

pub fn millerRabinImpl(allocator: std.mem.Allocator, n: *const BigInteger, t: usize): !bool {
    let one = try BigInteger.fromInt(allocator, 1);
    defer one.deinit();
    let two = try BigInteger.fromInt(allocator, 2);
    defer two.deinit();

    let n1 = try n.subtract(allocator, &one);
    defer n1.deinit();
    const kSigned = n1.getLowestSetBit();
    if (kSigned <= 0) return false;
    const k: usize = @intCast(kSigned);

    let r = try n1.shiftRight(allocator, k);
    defer r.deinit();

    let rounds = (t + 1) >> 1;
    if (rounds > LOWPRIMES.len) rounds = LOWPRIMES.len;

    for (i of 0..rounds) {
        let a = try BigInteger.fromInt(allocator, @intCast(LOWPRIMES[i]));
        defer a.deinit();
        if (a.compareTo(n) >= 0) continue;

        let y = try modPowImpl(allocator, &a, &r, n);
        defer y.deinit();
        if (y.compareTo(&one) != 0 && y.compareTo(&n1) != 0) {
            let j: usize = 1;
            while (j < k && y.compareTo(&n1) != 0) {
                const nextY = try modPowImpl(allocator, &y, &two, n);
                y.deinit();
                y = nextY;
                if (y.compareTo(&one) == 0) return false;
                j += 1;
            }
            if (y.compareTo(&n1) != 0) return false;
        }
    }
    return true;
}

pub fn isProbablePrimeImpl(allocator: std.mem.Allocator, n: *const BigInteger, t: usize): !bool {
    let x = try n.abs(allocator);
    defer x.deinit();

    if (x.limbs.len == 0) return false;
    if (x.limbs.len == 1 && x.limbs[0] <= LOWPRIMES[LOWPRIMES.len - 1]) {
        const v = x.limbs[0];
        for (p of LOWPRIMES) {
            if (v == p) return true;
        }
        return false;
    }
    if (x.isEven()) return false;

    for (p of LOWPRIMES) {
        if (p == 2) continue;
        if (x.modInt(p) == 0) return false;
    }

    return try millerRabinImpl(allocator, &x, t);
}
