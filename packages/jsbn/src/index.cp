// Source: npm/jsbn@1.1.0 (https://github.com/andyperlitch/jsbn, MIT) | Upstream LOC: 1361 -> CP LOC: 1106 (81.3%)
const std = @import("std");
import { OwnedBytes } from "cap:col";

import {
    DB, DB_USIZE, DV, DM, LOWPRIMES,
    int2char, char2int, nbits, clampList, cmpMag,
    addMag, subMag, mulMag, squareMag, mulAddSmall, divRemSmall, divRemMag,
    shlMag, shrMag, bitLengthMag, testBitMag, setBitMag, clearBitMag,
    lowestSetBitMag, bitCountMag
} from "./limbs.cp";
import {
    Classic, Barrett,
    modPowImpl, modPowIntImpl, gcdImpl, modInverseImpl, millerRabinImpl, isProbablePrimeImpl
} from "./modular.cp";

pub { DB, DV, DM, LOWPRIMES, int2char, char2int, nbits, Classic, Barrett };

pub struct DivRemResult {
    quot: BigInteger,
    rem: BigInteger,

    pub fn deinit(*_) {
        _.quot.deinit();
        _.rem.deinit();
    }
}

pub struct BigInteger {
    allocator: std.mem.Allocator,
    limbs: []u32,
    neg: bool,

    pub static fn init(allocator: std.mem.Allocator): !BigInteger {
        return BigInteger{
            allocator: allocator,
            limbs: try unsafe { allocator.alloc(u32, 0) },
            neg: false,
        };
    }

    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.limbs); }
        _.limbs = &.{};
        _.neg = false;
    }

    pub fn clone(allocator: std.mem.Allocator): !BigInteger {
        return BigInteger{
            allocator: allocator,
            limbs: try unsafe { allocator.dupe(u32, _.limbs) },
            neg: _.neg && _.limbs.len > 0,
        };
    }

    pub static fn fromInt(allocator: std.mem.Allocator, v: i32): !BigInteger {
        return try BigInteger.fromI64(allocator, @intCast(v));
    }

    pub static fn fromI64(allocator: std.mem.Allocator, v: i64): !BigInteger {
        if (v == 0) return try BigInteger.init(allocator);
        const isNeg = v < 0;
        let mag: u64 = if (isNeg) @intCast(-@as(i128, v)) else @intCast(v);
        let list = std.ArrayList(u32).empty;
        errdefer list.deinit(allocator);
        while (mag > 0) {
            try list.append(allocator, @intCast(mag & DM));
            mag >>= DB;
        }
        return BigInteger{
            allocator: allocator,
            limbs: try list.toOwnedSlice(allocator),
            neg: isNeg,
        };
    }

    pub static fn fromString(allocator: std.mem.Allocator, s: []const u8, radix: u32): !BigInteger {
        return try BigInteger.fromRadix(allocator, s, radix);
    }

    pub static fn fromRadix(allocator: std.mem.Allocator, raw: []const u8, radixVal: u32): !BigInteger {
        const radix = if (radixVal < 2 || radixVal > 36) 10 else radixVal;
        let s = std.mem.trim(u8, raw, " \t\r\n");
        let isNeg = false;
        if (s.len > 0 && s[0] == '-') {
            isNeg = true;
            s = s[1..];
        } else if (s.len > 0 && s[0] == '+') {
            s = s[1..];
        }
        if (radix == 16 && s.len >= 2 && s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) {
            s = s[2..];
        }

        let limbs = try unsafe { allocator.alloc(u32, 0) };
        errdefer { unsafe { allocator.free(limbs); } }

        for (c of s) {
            if (c == '_' || c == ' ') continue;
            const d = char2int(c);
            if (d < 0 || @as(u32, @intCast(d)) >= radix) continue;
            const next = try mulAddSmall(allocator, limbs, radix, @intCast(d));
            unsafe { allocator.free(limbs); }
            limbs = next;
        }

        return BigInteger{
            allocator: allocator,
            limbs: limbs,
            neg: isNeg && limbs.len > 0,
        };
    }

    pub static fn fromBytes(allocator: std.mem.Allocator, bytes: []const u8): !BigInteger {
        let limbs = try unsafe { allocator.alloc(u32, 0) };
        errdefer { unsafe { allocator.free(limbs); } }
        for (b of bytes) {
            const next = try mulAddSmall(allocator, limbs, 256, b);
            unsafe { allocator.free(limbs); }
            limbs = next;
        }
        return BigInteger{
            allocator: allocator,
            limbs: limbs,
            neg: false,
        };
    }

    pub fn isZero(): bool {
        return _.limbs.len == 0;
    }

    pub fn isEven(): bool {
        if (_.limbs.len == 0) return true;
        return (_.limbs[0] & 1) == 0;
    }

    pub fn signum(): i32 {
        if (_.limbs.len == 0) return 0;
        return if (_.neg) -1 else 1;
    }

    pub fn bitLength(): usize {
        return bitLengthMag(_.limbs);
    }

    pub fn intValue(): i32 {
        if (_.limbs.len == 0) return 0;
        let v: u64 = _.limbs[0];
        if (_.limbs.len > 1) v |= (@as(u64, _.limbs[1] & 0x3) << 30);
        const signed: i32 = @bitCast(@as(u32, @truncate(v)));
        return if (_.neg) 0 -% signed else signed;
    }

    pub fn shortValue(): i16 {
        return @truncate(_.intValue());
    }

    pub fn byteValue(): i8 {
        return @truncate(_.intValue());
    }

    pub fn toString(allocator: std.mem.Allocator, radixVal: u32): ![]u8 {
        return try _.toRadix(allocator, radixVal);
    }

    pub fn toHex(allocator: std.mem.Allocator): ![]u8 {
        return try _.toRadix(allocator, 16);
    }

    pub fn toRadix(allocator: std.mem.Allocator, radixVal: u32): ![]u8 {
        const radix = if (radixVal < 2 || radixVal > 36) 10 else radixVal;
        if (_.limbs.len == 0) return try unsafe { allocator.dupe(u8, "0") };

        let digits = OwnedBytes.init(allocator);

        let cur = try unsafe { allocator.dupe(u32, _.limbs) };
        defer { unsafe { allocator.free(cur); } }

        while (cur.len > 0) {
            const dr = try divRemSmall(allocator, cur, radix);
            unsafe { allocator.free(cur); }
            cur = dr.quot;
            try digits.appendByte(int2char(@intCast(dr.rem)));
        }

        if (_.neg) try digits.appendByte('-');
        std.mem.reverse(u8, digits.items);
        return try digits.toOwnedSlice();
    }

    pub fn toByteArray(allocator: std.mem.Allocator): ![]u8 {
        if (_.limbs.len == 0) {
            let z = try unsafe { allocator.alloc(u8, 1) };
            z[0] = 0;
            return z;
        }
        let bytes = OwnedBytes.init(allocator);
        let cur = try unsafe { allocator.dupe(u32, _.limbs) };
        defer { unsafe { allocator.free(cur); } }
        while (cur.len > 0) {
            const dr = try divRemSmall(allocator, cur, 256);
            unsafe { allocator.free(cur); }
            cur = dr.quot;
            try bytes.appendByte(@intCast(dr.rem));
        }
        std.mem.reverse(u8, bytes.items);
        return try bytes.toOwnedSlice();
    }

    pub fn abs(allocator: std.mem.Allocator): !BigInteger {
        return BigInteger{
            allocator: allocator,
            limbs: try unsafe { allocator.dupe(u32, _.limbs) },
            neg: false,
        };
    }

    pub fn negate(allocator: std.mem.Allocator): !BigInteger {
        return BigInteger{
            allocator: allocator,
            limbs: try unsafe { allocator.dupe(u32, _.limbs) },
            neg: if (_.limbs.len == 0) false else !_.neg,
        };
    }

    pub fn compareTo(other: *const BigInteger): i32 {
        const s1 = _.signum();
        const s2 = other.signum();
        if (s1 != s2) return if (s1 > s2) 1 else -1;
        if (s1 == 0) return 0;
        const mc = cmpMag(_.limbs, other.limbs);
        return if (_.neg) -mc else mc;
    }

    pub fn equals(other: *const BigInteger): bool {
        return _.compareTo(other) == 0;
    }

    pub fn min(allocator: std.mem.Allocator, other: *const BigInteger): !BigInteger {
        return if (_.compareTo(other) < 0) try _.clone(allocator) else try other.clone(allocator);
    }

    pub fn max(allocator: std.mem.Allocator, other: *const BigInteger): !BigInteger {
        return if (_.compareTo(other) > 0) try _.clone(allocator) else try other.clone(allocator);
    }

    pub fn add(allocator: std.mem.Allocator, other: *const BigInteger): !BigInteger {
        if (_.neg == other.neg) {
            const limbs = try addMag(allocator, _.limbs, other.limbs);
            return BigInteger{ allocator: allocator, limbs: limbs, neg: _.neg && limbs.len > 0 };
        }
        const cmp = cmpMag(_.limbs, other.limbs);
        if (cmp == 0) return try BigInteger.init(allocator);
        if (cmp > 0) {
            const limbs = try subMag(allocator, _.limbs, other.limbs);
            return BigInteger{ allocator: allocator, limbs: limbs, neg: _.neg && limbs.len > 0 };
        }
        const limbs = try subMag(allocator, other.limbs, _.limbs);
        return BigInteger{ allocator: allocator, limbs: limbs, neg: other.neg && limbs.len > 0 };
    }

    pub fn subtract(allocator: std.mem.Allocator, other: *const BigInteger): !BigInteger {
        const flipped = BigInteger{
            allocator: other.allocator,
            limbs: other.limbs,
            neg: if (other.limbs.len == 0) false else !other.neg,
        };
        return try _.add(allocator, &flipped);
    }

    pub fn multiply(allocator: std.mem.Allocator, other: *const BigInteger): !BigInteger {
        const limbs = try mulMag(allocator, _.limbs, other.limbs);
        return BigInteger{
            allocator: allocator,
            limbs: limbs,
            neg: (_.neg != other.neg) && limbs.len > 0,
        };
    }

    pub fn square(allocator: std.mem.Allocator): !BigInteger {
        const limbs = try squareMag(allocator, _.limbs);
        return BigInteger{ allocator: allocator, limbs: limbs, neg: false };
    }

    pub fn divideAndRemainder(allocator: std.mem.Allocator, other: *const BigInteger): !DivRemResult {
        const dr = try divRemMag(allocator, _.limbs, other.limbs);
        return DivRemResult{
            quot: BigInteger{
                allocator: allocator,
                limbs: dr.quot,
                neg: (_.neg != other.neg) && dr.quot.len > 0,
            },
            rem: BigInteger{
                allocator: allocator,
                limbs: dr.rem,
                neg: _.neg && dr.rem.len > 0,
            },
        };
    }

    pub fn divide(allocator: std.mem.Allocator, other: *const BigInteger): !BigInteger {
        let dr = try _.divideAndRemainder(allocator, other);
        dr.rem.deinit();
        return dr.quot;
    }

    pub fn remainder(allocator: std.mem.Allocator, other: *const BigInteger): !BigInteger {
        let dr = try _.divideAndRemainder(allocator, other);
        dr.quot.deinit();
        return dr.rem;
    }

    pub fn mod(allocator: std.mem.Allocator, m: *const BigInteger): !BigInteger {
        let r = try _.remainder(allocator, m);
        if (r.neg) {
            let mAbs = try m.abs(allocator);
            defer mAbs.deinit();
            const pos = try r.add(allocator, &mAbs);
            r.deinit();
            return pos;
        }
        return r;
    }

    pub fn modInt(n: u32): u32 {
        if (n == 0 || _.limbs.len == 0) return 0;
        let rem: u64 = 0;
        const n64: u64 = n;
        let i = _.limbs.len;
        while (i > 0) {
            i -= 1;
            rem = ((rem << DB) | @as(u64, _.limbs[i])) % n64;
        }
        return @intCast(rem);
    }

    pub fn pow(allocator: std.mem.Allocator, e: u32): !BigInteger {
        let result = try BigInteger.fromInt(allocator, 1);
        errdefer result.deinit();
        let base = try _.clone(allocator);
        defer base.deinit();
        let exp = e;
        while (exp > 0) {
            if ((exp & 1) != 0) {
                const next = try result.multiply(allocator, &base);
                result.deinit();
                result = next;
            }
            exp >>= 1;
            if (exp > 0) {
                const nextBase = try base.square(allocator);
                base.deinit();
                base = nextBase;
            }
        }
        return result;
    }

    pub fn shiftLeft(allocator: std.mem.Allocator, n: usize): !BigInteger {
        const limbs = try shlMag(allocator, _.limbs, n);
        return BigInteger{ allocator: allocator, limbs: limbs, neg: _.neg && limbs.len > 0 };
    }

    pub fn shiftRight(allocator: std.mem.Allocator, n: usize): !BigInteger {
        const limbs = try shrMag(allocator, _.limbs, n);
        return BigInteger{ allocator: allocator, limbs: limbs, neg: _.neg && limbs.len > 0 };
    }

    pub fn testBit(n: usize): bool {
        return testBitMag(_.limbs, n);
    }

    pub fn setBit(allocator: std.mem.Allocator, n: usize): !BigInteger {
        const limbs = try setBitMag(allocator, _.limbs, n);
        return BigInteger{ allocator: allocator, limbs: limbs, neg: _.neg && limbs.len > 0 };
    }

    pub fn clearBit(allocator: std.mem.Allocator, n: usize): !BigInteger {
        const limbs = try clearBitMag(allocator, _.limbs, n);
        return BigInteger{ allocator: allocator, limbs: limbs, neg: _.neg && limbs.len > 0 };
    }

    pub fn flipBit(allocator: std.mem.Allocator, n: usize): !BigInteger {
        return if (_.testBit(n)) try _.clearBit(allocator, n) else try _.setBit(allocator, n);
    }

    pub fn getLowestSetBit(): i64 {
        return lowestSetBitMag(_.limbs);
    }

    pub fn bitCount(): usize {
        return bitCountMag(_.limbs);
    }

    pub fn bitwiseAnd(allocator: std.mem.Allocator, other: *const BigInteger): !BigInteger {
        const minLen = @min(_.limbs.len, other.limbs.len);
        let out = std.ArrayList(u32).empty;
        errdefer out.deinit(allocator);
        try out.resize(allocator, minLen);
        for (i of 0..minLen) out.items[i] = _.limbs[i] & other.limbs[i];
        clampList(&out);
        return BigInteger{ allocator: allocator, limbs: try out.toOwnedSlice(allocator), neg: false };
    }

    pub fn bitwiseOr(allocator: std.mem.Allocator, other: *const BigInteger): !BigInteger {
        const maxLen = @max(_.limbs.len, other.limbs.len);
        let out = std.ArrayList(u32).empty;
        errdefer out.deinit(allocator);
        try out.resize(allocator, maxLen);
        for (i of 0..maxLen) {
            const a: u32 = if (i < _.limbs.len) _.limbs[i] else 0;
            const b: u32 = if (i < other.limbs.len) other.limbs[i] else 0;
            out.items[i] = a | b;
        }
        clampList(&out);
        return BigInteger{ allocator: allocator, limbs: try out.toOwnedSlice(allocator), neg: false };
    }

    pub fn bitwiseXor(allocator: std.mem.Allocator, other: *const BigInteger): !BigInteger {
        const maxLen = @max(_.limbs.len, other.limbs.len);
        let out = std.ArrayList(u32).empty;
        errdefer out.deinit(allocator);
        try out.resize(allocator, maxLen);
        for (i of 0..maxLen) {
            const a: u32 = if (i < _.limbs.len) _.limbs[i] else 0;
            const b: u32 = if (i < other.limbs.len) other.limbs[i] else 0;
            out.items[i] = a ^ b;
        }
        clampList(&out);
        return BigInteger{ allocator: allocator, limbs: try out.toOwnedSlice(allocator), neg: false };
    }

    pub fn andNot(allocator: std.mem.Allocator, other: *const BigInteger): !BigInteger {
        let out = std.ArrayList(u32).empty;
        errdefer out.deinit(allocator);
        try out.resize(allocator, _.limbs.len);
        for (i of 0.._.limbs.len) {
            const b: u32 = if (i < other.limbs.len) other.limbs[i] else 0;
            out.items[i] = _.limbs[i] & ~b;
        }
        clampList(&out);
        return BigInteger{ allocator: allocator, limbs: try out.toOwnedSlice(allocator), neg: false };
    }

    pub fn bitwiseNot(allocator: std.mem.Allocator): !BigInteger {
        let one = try BigInteger.fromInt(allocator, 1);
        defer one.deinit();
        let neg = try _.negate(allocator);
        defer neg.deinit();
        return try neg.subtract(allocator, &one);
    }

    pub fn modPow(allocator: std.mem.Allocator, exp: *const BigInteger, m: *const BigInteger): !BigInteger {
        return try modPowImpl(allocator, _, exp, m);
    }

    pub fn modPowInt(allocator: std.mem.Allocator, e: u64, m: *const BigInteger): !BigInteger {
        return try modPowIntImpl(allocator, _, e, m);
    }

    pub fn modInverse(allocator: std.mem.Allocator, m: *const BigInteger): !BigInteger {
        return try modInverseImpl(allocator, _, m);
    }

    pub fn gcd(allocator: std.mem.Allocator, other: *const BigInteger): !BigInteger {
        return try gcdImpl(allocator, _, other);
    }

    pub fn millerRabin(allocator: std.mem.Allocator, t: usize): !bool {
        return try millerRabinImpl(allocator, _, t);
    }

    pub fn isProbablePrime(allocator: std.mem.Allocator, t: usize): !bool {
        return try isProbablePrimeImpl(allocator, &_, t);
    }
}

pub fn nbi(allocator: std.mem.Allocator): !BigInteger {
    return try BigInteger.init(allocator);
}

pub fn nbv(allocator: std.mem.Allocator, v: i32): !BigInteger {
    return try BigInteger.fromInt(allocator, v);
}
