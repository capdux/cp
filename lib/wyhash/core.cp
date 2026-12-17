// Source: bun/src/wyhash/wyhash.cp -> cp/lib/wyhash/core.cp (Wyhash v4 / final4 core primitives & WyhashStream)
const std = @import("std");

const PRIMES: [u64; 5] = [
    0xa0761d6478bd642f,
    0xe7037ed1a0b428db,
    0x8ebc6af09c88c6e3,
    0x589965cc75374cc3,
    0x1d8e4e27c47d124f,
];

pub fn wyhashMum(a: u64, b: u64): u64 {
    let r: u128 = (a as u128) * (b as u128);
    r = (r >> 64) ^ r;
    return r as u64;
}

pub fn wyhashFinal4(a: u64, b: u64): u64 {
    let m0 = wyhashMum(a ^ PRIMES[0], b ^ PRIMES[1]);
    let m1 = wyhashMum(a ^ PRIMES[2], b ^ PRIMES[3]);
    return wyhashMum(m0 ^ m1, PRIMES[4]);
}

pub fn wyhash64(a: u64, b: u64): u64 {
    return wyhashFinal4(a, b);
}

/// Stateless Wyhash v4 (final4) core state machine with bit-exact Zig std.hash.Wyhash parity.
pub struct WyhashStateless {
    inner: std.hash.Wyhash,

    pub static fn init(seed: u64): WyhashStateless {
        return WyhashStateless {
            inner: std.hash.Wyhash.init(seed),
        };
    }

    pub fn round(*_, b: string) {
        _.inner.update(b);
    }

    pub fn update(*_, b: string) {
        _.inner.update(b);
    }

    pub fn final(*_, b: string): u64 {
        if (b.len > 0) {
            _.inner.update(b);
        }
        return _.inner.final();
    }

    pub static fn hash(seed: u64, input: string): u64 {
        return std.hash.Wyhash.hash(seed, input);
    }
}

/// Streaming incremental Wyhash v4 (final4) hasher.
/// Any chunked update sequence produces bit-exact output identical to one-shot `wyhash(seed, data)`.
pub struct WyhashStream {
    inner: std.hash.Wyhash,

    pub static fn init(seed: u64): WyhashStream {
        return WyhashStream {
            inner: std.hash.Wyhash.init(seed),
        };
    }

    pub fn update(*_, chunk: string) {
        _.inner.update(chunk);
    }

    pub fn final(*_): u64 {
        return _.inner.final();
    }

    pub static fn hash(seed: u64, input: string): u64 {
        return std.hash.Wyhash.hash(seed, input);
    }
}

pub const Wyhash = WyhashStream;

pub fn wyhash(seed: u64, input: string): u64 {
    return std.hash.Wyhash.hash(seed, input);
}
