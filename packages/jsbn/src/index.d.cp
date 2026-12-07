// Type definitions for CP

import { DB, DB_USIZE, DV, DM, LOWPRIMES, int2char, char2int, nbits, clampList, cmpMag, addMag, subMag, mulMag, squareMag, mulAddSmall, divRemSmall, divRemMag, shlMag, shrMag, bitLengthMag, testBitMag, setBitMag, clearBitMag, lowestSetBitMag, bitCountMag } from "./limbs.cp";
import { Classic, Barrett, modPowImpl, modPowIntImpl, gcdImpl, modInverseImpl, millerRabinImpl, isProbablePrimeImpl } from "./modular.cp";
export class DivRemResult {
    quot: BigInteger,
    rem: BigInteger,
    fn deinit(_: auto);
}

export class BigInteger {
    allocator: std.mem.Allocator,
    limbs: []u32,
    neg: bool,
    fn init(allocator: std.mem.Allocator): !BigInteger;
    fn deinit(_: auto);
    fn clone(allocator: std.mem.Allocator): !BigInteger;
    fn fromInt(allocator: std.mem.Allocator, v: i32): !BigInteger;
    fn fromI64(allocator: std.mem.Allocator, v: i64): !BigInteger;
    fn fromString(allocator: std.mem.Allocator, s: &[]u8, radix: u32): !BigInteger;
    fn fromRadix(allocator: std.mem.Allocator, raw: &[]u8, radixVal: u32): !BigInteger;
    fn fromBytes(allocator: std.mem.Allocator, bytes: &[]u8): !BigInteger;
    fn isZero(): bool;
    fn isEven(): bool;
    fn signum(): i32;
    fn bitLength(): usize;
    fn intValue(): i32;
    fn shortValue(): i16;
    fn byteValue(): i8;
    fn toString(allocator: std.mem.Allocator, radixVal: u32): ![]u8;
    fn toHex(allocator: std.mem.Allocator): ![]u8;
    fn toRadix(allocator: std.mem.Allocator, radixVal: u32): ![]u8;
    fn toByteArray(allocator: std.mem.Allocator): ![]u8;
    fn abs(allocator: std.mem.Allocator): !BigInteger;
    fn negate(allocator: std.mem.Allocator): !BigInteger;
    fn compareTo(other: &BigInteger): i32;
    fn equals(other: &BigInteger): bool;
    fn min(allocator: std.mem.Allocator, other: &BigInteger): !BigInteger;
    fn max(allocator: std.mem.Allocator, other: &BigInteger): !BigInteger;
    fn add(allocator: std.mem.Allocator, other: &BigInteger): !BigInteger;
    fn subtract(allocator: std.mem.Allocator, other: &BigInteger): !BigInteger;
    fn multiply(allocator: std.mem.Allocator, other: &BigInteger): !BigInteger;
    fn square(allocator: std.mem.Allocator): !BigInteger;
    fn divideAndRemainder(allocator: std.mem.Allocator, other: &BigInteger): !DivRemResult;
    fn divide(allocator: std.mem.Allocator, other: &BigInteger): !BigInteger;
    fn remainder(allocator: std.mem.Allocator, other: &BigInteger): !BigInteger;
    fn mod(allocator: std.mem.Allocator, m: &BigInteger): !BigInteger;
    fn modInt(n: u32): u32;
    fn pow(allocator: std.mem.Allocator, e: u32): !BigInteger;
    fn shiftLeft(allocator: std.mem.Allocator, n: usize): !BigInteger;
    fn shiftRight(allocator: std.mem.Allocator, n: usize): !BigInteger;
    fn testBit(n: usize): bool;
    fn setBit(allocator: std.mem.Allocator, n: usize): !BigInteger;
    fn clearBit(allocator: std.mem.Allocator, n: usize): !BigInteger;
    fn flipBit(allocator: std.mem.Allocator, n: usize): !BigInteger;
    fn getLowestSetBit(): i64;
    fn bitCount(): usize;
    fn bitwiseAnd(allocator: std.mem.Allocator, other: &BigInteger): !BigInteger;
    fn bitwiseOr(allocator: std.mem.Allocator, other: &BigInteger): !BigInteger;
    fn bitwiseXor(allocator: std.mem.Allocator, other: &BigInteger): !BigInteger;
    fn andNot(allocator: std.mem.Allocator, other: &BigInteger): !BigInteger;
    fn bitwiseNot(allocator: std.mem.Allocator): !BigInteger;
    fn modPow(allocator: std.mem.Allocator, exp: &BigInteger, m: &BigInteger): !BigInteger;
    fn modPowInt(allocator: std.mem.Allocator, e: u64, m: &BigInteger): !BigInteger;
    fn modInverse(allocator: std.mem.Allocator, m: &BigInteger): !BigInteger;
    fn gcd(allocator: std.mem.Allocator, other: &BigInteger): !BigInteger;
    fn millerRabin(allocator: std.mem.Allocator, t: usize): !bool;
    fn isProbablePrime(allocator: std.mem.Allocator, t: usize): !bool;
}

export fn nbi(allocator: std.mem.Allocator): !BigInteger;
export fn nbv(allocator: std.mem.Allocator, v: i32): !BigInteger;
