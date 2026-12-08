// File sealing flags and SealsSet representation for Linux memfd.
const std = @import("std");

pub const F_SEAL_SEAL: u32 = 0x0001;
pub const F_SEAL_SHRINK: u32 = 0x0002;
pub const F_SEAL_GROW: u32 = 0x0004;
pub const F_SEAL_WRITE: u32 = 0x0008;
pub const F_SEAL_FUTURE_WRITE: u32 = 0x0010;

pub const FileSeal = enum {
    seal_shrink,
    seal_grow,
    seal_write,
    seal_seal,
    seal_future_write,

    pub fn bitflags(): u32 {
        return switch (_) {
            .seal_seal => F_SEAL_SEAL,
            .seal_shrink => F_SEAL_SHRINK,
            .seal_grow => F_SEAL_GROW,
            .seal_write => F_SEAL_WRITE,
            .seal_future_write => F_SEAL_FUTURE_WRITE,
        };
    }
};

pub struct SealsHashSet {
    pub bits: u32,

    pub static fn init(): SealsHashSet {
        return SealsHashSet{ .bits = 0 };
    }

    pub static fn fromBits(bits: u32): SealsHashSet {
        return SealsHashSet{ .bits = bits };
    }

    pub fn insert(*_, seal: FileSeal) {
        _.bits |= seal.bitflags();
    }

    pub fn remove(*_, seal: FileSeal) {
        _.bits &= ~seal.bitflags();
    }

    pub fn contains(seal: FileSeal): bool {
        return (_.bits & seal.bitflags()) != 0;
    }

    pub fn isEmpty(): bool {
        return _.bits == 0;
    }

    pub fn len(): usize {
        return @popCount(_.bits & (F_SEAL_SEAL | F_SEAL_SHRINK | F_SEAL_GROW | F_SEAL_WRITE | F_SEAL_FUTURE_WRITE));
    }

    pub fn rawBits(): u32 {
        return _.bits;
    }

    pub fn eql(other: SealsHashSet): bool {
        return _.bits == other.bits;
    }
}

pub fn sealsToBitflags(seals: []const FileSeal): u32 {
    let bits: u32 = 0;
    let i: usize = 0;
    while (i < seals.len) {
        bits |= seals[i].bitflags();
        i += 1;
    }
    return bits;
}

pub fn bitflagsToSeals(bitflags: u32): SealsHashSet {
    let sset = SealsHashSet.init();
    if ((bitflags & F_SEAL_SEAL) != 0) sset.insert(.seal_seal);
    if ((bitflags & F_SEAL_SHRINK) != 0) sset.insert(.seal_shrink);
    if ((bitflags & F_SEAL_GROW) != 0) sset.insert(.seal_grow);
    if ((bitflags & F_SEAL_WRITE) != 0) sset.insert(.seal_write);
    if ((bitflags & F_SEAL_FUTURE_WRITE) != 0) sset.insert(.seal_future_write);
    return sset;
}
