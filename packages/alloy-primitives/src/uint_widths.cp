// Multi-width unsigned integers (U192, U96, U48, U24) and fixed-width batch utilities
// Matching alloy-primitives/src/aliases.rs & bits/macros.rs
const std = @import("std");
import { AlloyErr, Ordering } from "./errors.cp";
import { U256 } from "./uint256.cp";

// 192-bit unsigned integer (Solidity uint192, ERC-4337 nonce key)
pub struct U192 {
    pub inner: U256 = U256.ZERO;

    pub const ZERO: U192 = U192{ inner: U256.ZERO };
    pub const ONE: U192 = U192{ inner: U256.ONE };
    pub const MAX: U192 = U192{
        inner: U256{ limbs: [0xffffffffffffffff, 0xffffffffffffffff, 0xffffffffffffffff, 0] },
    };
    pub const BITS: usize = 192;
    pub const BYTES: usize = 24;

    pub static fn tryFromU256(v: U256): !U192 {
        if (v.limbs[3] != 0) {
            return AlloyErr.Overflow;
        }
        return U192{ inner: v };
    }

    pub static fn fromU64(v: u64): U192 {
        return U192{ inner: U256.fromU64(v) };
    }

    pub static fn fromU128(v: u128): U192 {
        return U192{ inner: U256.fromU128(v) };
    }

    pub static fn fromBeBytes(bytes: [24]u8): U192 {
        let full: [32]u8 = [0; 32];
        @memcpy(full[8..32], &bytes);
        return U192{ inner: U256.fromBeBytes(full) };
    }

    pub static fn fromLeBytes(bytes: [24]u8): U192 {
        let full: [32]u8 = [0; 32];
        @memcpy(full[0..24], &bytes);
        return U192{ inner: U256.fromLeBytes(full) };
    }

    pub fn toBeBytes(): [24]u8 {
        const full = _.inner.toBeBytes();
        let out: [24]u8 = [0; 24];
        @memcpy(&out, full[8..32]);
        return out;
    }

    pub fn toLeBytes(): [24]u8 {
        const full = _.inner.toLeBytes();
        let out: [24]u8 = [0; 24];
        @memcpy(&out, full[0..24]);
        return out;
    }

    pub fn toU256(): U256 { return _.inner; }
    pub fn isZero(): bool { return _.inner.isZero(); }
    pub fn eql(other: U192): bool { return _.inner.eql(other.inner); }
    pub fn cmp(other: U192): Ordering { return _.inner.cmp(other.inner); }

    pub fn checkedAdd(other: U192): U192? {
        const sum = _.inner.checkedAdd(other.inner) orelse return null;
        return U192.tryFromU256(sum) catch return null;
    }

    pub fn checkedSub(other: U192): U192? {
        const diff = _.inner.checkedSub(other.inner) orelse return null;
        return U192{ inner: diff };
    }

    pub fn checkedMul(other: U192): U192? {
        const prod = _.inner.checkedMul(other.inner) orelse return null;
        return U192.tryFromU256(prod) catch return null;
    }

    pub fn checkedDiv(other: U192): U192? {
        const q = _.inner.checkedDiv(other.inner) orelse return null;
        return U192{ inner: q };
    }

    pub static fn fromDecStr(s: string): !U192 {
        const v = U256.fromDecStr(s)?;
        return U192.tryFromU256(v);
    }

    pub fn toDecString(alloc: std.mem.Allocator): ![]u8 {
        return _.inner.toDecString(alloc);
    }
}

// 96-bit unsigned integer (Solidity uint96, Compound/Uniswap voting power)
pub struct U96 {
    pub value: u128 = 0;

    pub const ZERO: U96 = U96{ value: 0 };
    pub const ONE: U96 = U96{ value: 1 };
    pub const MAX_VAL: u128 = 79228162514264337593543950335;
    pub const BITS: usize = 96;
    pub const BYTES: usize = 12;

    pub static fn tryFromU128(v: u128): !U96 {
        if (v > U96.MAX_VAL) { return AlloyErr.Overflow; }
        return U96{ value: v };
    }

    pub static fn fromU64(v: u64): U96 {
        return U96{ value: v as u128 };
    }

    pub static fn fromBeBytes(bytes: [12]u8): U96 {
        let full: [16]u8 = [0; 16];
        @memcpy(full[4..16], &bytes);
        return U96{ value: std.mem.readInt(u128, &full, .big) };
    }

    pub fn toBeBytes(): [12]u8 {
        let full: [16]u8 = [0; 16];
        std.mem.writeInt(u128, &full, _.value, .big);
        let out: [12]u8 = [0; 12];
        @memcpy(&out, full[4..16]);
        return out;
    }

    pub fn checkedAdd(other: U96): U96? {
        const sum = std.math.add(u128, _.value, other.value) catch return null;
        return U96.tryFromU128(sum) catch return null;
    }

    pub fn checkedSub(other: U96): U96? {
        if (_.value < other.value) { return null; }
        return U96{ value: _.value - other.value };
    }

    pub fn checkedMul(other: U96): U96? {
        const prod = std.math.mul(u128, _.value, other.value) catch return null;
        return U96.tryFromU128(prod) catch return null;
    }

    pub fn eql(other: U96): bool { return _.value == other.value; }
    pub fn toU256(): U256 { return U256.fromU128(_.value); }
}

// 48-bit unsigned integer (Solidity uint48, EIP-4337 validUntil/validAfter timestamps)
pub struct U48 {
    pub value: u64 = 0;

    pub const ZERO: U48 = U48{ value: 0 };
    pub const MAX_VAL: u64 = 281474976710655;
    pub const BITS: usize = 48;
    pub const BYTES: usize = 6;

    pub static fn tryFromU64(v: u64): !U48 {
        if (v > U48.MAX_VAL) { return AlloyErr.Overflow; }
        return U48{ value: v };
    }

    pub static fn fromBeBytes(bytes: [6]u8): U48 {
        let full: [8]u8 = [0; 8];
        @memcpy(full[2..8], &bytes);
        return U48{ value: std.mem.readInt(u64, &full, .big) };
    }

    pub fn toBeBytes(): [6]u8 {
        let full: [8]u8 = [0; 8];
        std.mem.writeInt(u64, &full, _.value, .big);
        let out: [6]u8 = [0; 6];
        @memcpy(&out, full[2..8]);
        return out;
    }

    pub fn checkedAdd(other: U48): U48? {
        return U48.tryFromU64(_.value + other.value) catch return null;
    }

    pub fn checkedSub(other: U48): U48? {
        if (_.value < other.value) { return null; }
        return U48{ value: _.value - other.value };
    }

    pub fn eql(other: U48): bool { return _.value == other.value; }
}

// 24-bit unsigned integer (Solidity uint24, Uniswap V3 pool fee tiers: 100, 500, 3000, 10000)
pub struct U24 {
    pub value: u32 = 0;

    pub const ZERO: U24 = U24{ value: 0 };
    pub const MAX_VAL: u32 = 16777215;
    pub const BITS: usize = 24;
    pub const BYTES: usize = 3;

    pub static fn tryFromU32(v: u32): !U24 {
        if (v > U24.MAX_VAL) { return AlloyErr.Overflow; }
        return U24{ value: v };
    }

    pub static fn fromBeBytes(bytes: [3]u8): U24 {
        const v: u32 = ((bytes[0] as u32) << 16) | ((bytes[1] as u32) << 8) | (bytes[2] as u32);
        return U24{ value: v };
    }

    pub fn toBeBytes(): [3]u8 {
        return [
            ((_.value >> 16) & 0xff) as u8,
            ((_.value >> 8) & 0xff) as u8,
            (_.value & 0xff) as u8,
        ];
    }

    pub fn checkedAdd(other: U24): U24? {
        return U24.tryFromU32(_.value + other.value) catch return null;
    }

    pub fn checkedSub(other: U24): U24? {
        if (_.value < other.value) { return null; }
        return U24{ value: _.value - other.value };
    }

    pub fn eql(other: U24): bool { return _.value == other.value; }
}

// ERC-4337 Account Abstraction 256-bit nonce packing: (key: U192 << 64) | sequence: u64
pub struct PackedNonce {
    pub key: U192;
    pub sequence: u64;

    pub fn pack(): U256 {
        return _.key.toU256().shl(64).bitOr(U256.fromU64(_.sequence));
    }

    pub static fn unpack(nonce: U256): PackedNonce {
        const seq = nonce.lowU64();
        const key_u256 = nonce.shr(64);
        const key = U192.tryFromU256(key_u256) catch unreachable;
        return PackedNonce{ key: key, sequence: seq };
    }
}
