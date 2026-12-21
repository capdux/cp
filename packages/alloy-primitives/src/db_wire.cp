// PostgreSQL binary NUMERIC wire codec, AddressSet/B256Set/SelectorMap, and SQLx/Diesel helpers
// Ported from alloy-primitives/src/{postgres,sqlx,diesel}.rs & map/{mod,fixed,hasher}.rs
const std = @import("std");
import { AlloyErr } from "./errors.cp";
import { B256, Selector } from "./fixed_bytes.cp";
import { Address } from "./address.cp";
import { U256 } from "./uint256.cp";
import { I256, Sign } from "./signed.cp";
import { AddressMap, B256Map, hashSelector } from "./common.cp";

// PostgreSQL binary NUMERIC format constants:
// Header: ndigits (u16 BE), weight (i16 BE), sign (u16 BE), dscale (u16 BE)
// Body: ndigits x base-10000 digits (u16 BE each, 0..9999)
pub const PG_NUMERIC_POS: u16 = 0x0000;
pub const PG_NUMERIC_NEG: u16 = 0x4000;
pub const PG_NUMERIC_NAN: u16 = 0xC000;
pub const PG_NUMERIC_BASE: u64 = 10000;

pub fn pgEncodeU256Numeric(alloc: std.mem.Allocator, val: U256): ![]u8 {
    if (val.isZero()) {
        let out = unsafe { alloc.alloc(u8, 8) }?;
        @memset(out, 0);
        return out;
    }
    let digits_rev: [24]u16 = [0; 24];
    let count: usize = 0;
    let cur = val;
    const base = U256.fromU64(PG_NUMERIC_BASE);
    while (!cur.isZero()) {
        const dr = cur.divRem(base) catch unreachable;
        digits_rev[count] = dr.remainder.limbs[0] as u16;
        count += 1;
        cur = dr.quotient;
    }
    // Trim trailing zero base-10000 groups from least-significant end while preserving weight
    const weight: i16 = (count - 1) as i16;
    let low_idx: usize = 0;
    while (low_idx < count && digits_rev[low_idx] == 0) {
        low_idx += 1;
    }
    const ndigits = count - low_idx;
    let out = unsafe { alloc.alloc(u8, 8 + ndigits * 2) }?;
    std.mem.writeInt(u16, out[0..2], ndigits as u16, .big);
    std.mem.writeInt(i16, out[2..4], weight, .big);
    std.mem.writeInt(u16, out[4..6], PG_NUMERIC_POS, .big);
    std.mem.writeInt(u16, out[6..8], 0, .big);
    let i: usize = 0;
    while (i < ndigits) {
        const d = digits_rev[count - 1 - i];
        std.mem.writeInt(u16, out[(8 + i * 2)..(10 + i * 2)][0..2], d, .big);
        i += 1;
    }
    return out;
}

pub fn pgDecodeU256Numeric(raw: []const u8): !U256 {
    if (raw.len < 8) {
        return AlloyErr.BorshUnexpectedEof;
    }
    const ndigits = std.mem.readInt(u16, raw[0..2], .big) as usize;
    const weight = std.mem.readInt(i16, raw[2..4], .big);
    const pg_sign = std.mem.readInt(u16, raw[4..6], .big);
    const dscale = std.mem.readInt(u16, raw[6..8], .big);
    * = dscale;
    if (pg_sign != PG_NUMERIC_POS) {
        return AlloyErr.Underflow;
    }
    if (raw.len < 8 + ndigits * 2) {
        return AlloyErr.BorshUnexpectedEof;
    }
    if (ndigits == 0) {
        return U256.ZERO;
    }
    if (weight < 0) {
        return AlloyErr.InvalidDigit;
    }
    const total_groups = (weight as usize) + 1;
    if (ndigits > total_groups) {
        // Non-zero fractional digits present
        return AlloyErr.InvalidDigit;
    }
    let acc = U256.ZERO;
    const base = U256.fromU64(PG_NUMERIC_BASE);
    let i: usize = 0;
    while (i < total_groups) {
        acc = acc.checkedMul(base) orelse return AlloyErr.Overflow;
        if (i < ndigits) {
            const d = std.mem.readInt(u16, raw[(8 + i * 2)..(10 + i * 2)][0..2], .big);
            if (d >= 10000) {
                return AlloyErr.InvalidDigit;
            }
            acc = acc.checkedAdd(U256.fromU64(d as u64)) orelse return AlloyErr.Overflow;
        }
        i += 1;
    }
    return acc;
}

pub fn pgEncodeI256Numeric(alloc: std.mem.Allocator, val: I256): ![]u8 {
    const sa = val.intoSignAndAbs();
    let encoded = pgEncodeU256Numeric(alloc, sa.abs)?;
    if (sa.sign == .Negative && !sa.abs.isZero()) {
        std.mem.writeInt(u16, encoded[4..6], PG_NUMERIC_NEG, .big);
    }
    return encoded;
}

pub fn pgDecodeI256Numeric(raw: []const u8): !I256 {
    if (raw.len < 8) {
        return AlloyErr.BorshUnexpectedEof;
    }
    const pg_sign = std.mem.readInt(u16, raw[4..6], .big);
    if (pg_sign != PG_NUMERIC_POS && pg_sign != PG_NUMERIC_NEG) {
        return AlloyErr.InvalidSign;
    }
    let tmp_hdr: [8]u8 = [0; 8];
    @memcpy(&tmp_hdr, raw[0..8]);
    // Decode magnitude directly
    const ndigits = std.mem.readInt(u16, raw[0..2], .big) as usize;
    const weight = std.mem.readInt(i16, raw[2..4], .big);
    if (raw.len < 8 + ndigits * 2) {
        return AlloyErr.BorshUnexpectedEof;
    }
    if (ndigits == 0) {
        return I256.ZERO;
    }
    if (weight < 0) {
        return AlloyErr.InvalidDigit;
    }
    const total_groups = (weight as usize) + 1;
    if (ndigits > total_groups) {
        return AlloyErr.InvalidDigit;
    }
    let acc = U256.ZERO;
    const base = U256.fromU64(PG_NUMERIC_BASE);
    let i: usize = 0;
    while (i < total_groups) {
        acc = acc.checkedMul(base) orelse return AlloyErr.Overflow;
        if (i < ndigits) {
            const d = std.mem.readInt(u16, raw[(8 + i * 2)..(10 + i * 2)][0..2], .big);
            if (d >= 10000) {
                return AlloyErr.InvalidDigit;
            }
            acc = acc.checkedAdd(U256.fromU64(d as u64)) orelse return AlloyErr.Overflow;
        }
        i += 1;
    }
    const s_sign = if (pg_sign == PG_NUMERIC_NEG) Sign.Negative else Sign.Positive;
    return I256.checkedFromSignAndAbs(s_sign, acc) orelse AlloyErr.Overflow;
}

// HashSet specialized for Ethereum `Address`
pub struct AddressSet {
    pub inner: AddressMap(bool);

    pub static fn init(alloc: std.mem.Allocator): AddressSet {
        return AddressSet{ inner: AddressMap(bool).init(alloc) };
    }

    pub fn deinit(*_) {
        _.inner.deinit();
    }

    pub fn len(): usize { return _.inner.len(); }
    pub fn isEmpty(): bool { return _.inner.isEmpty(); }

    pub fn insert(*_, addr: Address): !bool {
        const existed = _.inner.contains(addr);
        _.inner.put(addr, true)?;
        return !existed;
    }

    pub fn contains(addr: Address): bool {
        return _.inner.contains(addr);
    }

    pub fn remove(*_, addr: Address): bool {
        return _.inner.remove(addr) != null;
    }

    pub fn clear(*_) {
        _.inner.clear();
    }
}

// HashSet specialized for `B256`
pub struct B256Set {
    pub inner: B256Map(bool);

    pub static fn init(alloc: std.mem.Allocator): B256Set {
        return B256Set{ inner: B256Map(bool).init(alloc) };
    }

    pub fn deinit(*_) {
        _.inner.deinit();
    }

    pub fn len(): usize { return _.inner.len(); }
    pub fn isEmpty(): bool { return _.inner.isEmpty(); }

    pub fn insert(*_, h: B256): !bool {
        const existed = _.inner.contains(h);
        _.inner.put(h, true)?;
        return !existed;
    }

    pub fn contains(h: B256): bool {
        return _.inner.contains(h);
    }

    pub fn remove(*_, h: B256): bool {
        return _.inner.remove(h) != null;
    }
}

// Open-addressed hash map keyed by 4-byte `Selector`
pub fn SelectorMap(comptime V: type): type {
    return struct {
        pub const Entry = struct {
            pub key: Selector = Selector.ZERO;
            pub value: V = undefined;
            pub state: u8 = 0;
        };

        pub alloc: std.mem.Allocator;
        pub slots: []Entry = &.{},
        pub count: usize = 0;
        pub tombstones: usize = 0;

        pub static fn init(alloc: std.mem.Allocator): @This() {
            return @This(){ alloc: alloc };
        }

        pub fn deinit(*_) {
            if (_.slots.len > 0) {
                unsafe { _.alloc.free(_.slots); }
            }
            _.slots = &.{};
            _.count = 0;
            _.tombstones = 0;
        }

        pub fn len(): usize { return _.count; }
        pub fn isEmpty(): bool { return _.count == 0; }

        fn grow(*_, new_cap: usize): !void {
            let new_slots = unsafe { _.alloc.alloc(Entry, new_cap) }?;
            let i: usize = 0;
            while (i < new_cap) {
                new_slots[i] = Entry{};
                i += 1;
            }
            const mask = new_cap - 1;
            let old_i: usize = 0;
            while (old_i < _.slots.len) {
                if (_.slots[old_i].state == 1) {
                    const k = _.slots[old_i].key;
                    let idx = (hashSelector(k) as usize) & mask;
                    while (new_slots[idx].state == 1) {
                        idx = (idx + 1) & mask;
                    }
                    new_slots[idx] = _.slots[old_i];
                }
                old_i += 1;
            }
            if (_.slots.len > 0) {
                unsafe { _.alloc.free(_.slots); }
            }
            _.slots = new_slots;
            _.tombstones = 0;
        }

        pub fn put(*_, key: Selector, value: V): !void {
            if (_.slots.len == 0) {
                _.grow(16)?;
            } else if ((_.count + _.tombstones + 1) * 4 >= _.slots.len * 3) {
                _.grow(_.slots.len * 2)?;
            }
            const mask = _.slots.len - 1;
            let idx = (hashSelector(key) as usize) & mask;
            while (true) {
                const st = _.slots[idx].state;
                if (st == 0 || st == 2) {
                    if (st == 2) { _.tombstones -= 1; }
                    _.slots[idx] = Entry{ key: key, value: value, state: 1 };
                    _.count += 1;
                    return;
                }
                if (st == 1 && _.slots[idx].key.eql(key)) {
                    _.slots[idx].value = value;
                    return;
                }
                idx = (idx + 1) & mask;
            }
        }

        pub fn get(key: Selector): V? {
            if (_.slots.len == 0) { return null; }
            const mask = _.slots.len - 1;
            let idx = (hashSelector(key) as usize) & mask;
            let probes: usize = 0;
            while (probes < _.slots.len) {
                const st = _.slots[idx].state;
                if (st == 0) { return null; }
                if (st == 1 && _.slots[idx].key.eql(key)) {
                    return _.slots[idx].value;
                }
                idx = (idx + 1) & mask;
                probes += 1;
            }
            return null;
        }

        pub fn contains(key: Selector): bool {
            return _.get(key) != null;
        }
    };
}
