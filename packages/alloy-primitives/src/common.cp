// Common Ethereum types (`TxKind`, `Sealed<T>`), fast fixed-byte maps (`AddressMap`, `B256Map`, `FbHasher`),
// and SQL/Postgres binary wire helpers (ported from common.rs, sealed.rs, map/*.rs, postgres.rs, sqlx.rs, diesel.rs)
const std = @import("std");
import { AlloyErr, Ordering, eqlBytes, rlpEncodeBytes, rlpDecodeBytes } from "./errors.cp";
import { hexEncodePrefixed, hexDecode } from "./hex_codec.cp";
import { keccak256Raw, fnv1a64 } from "./keccak.cp";
import { B256, Selector } from "./fixed_bytes.cp";
import { Address } from "./address.cp";
import { U256 } from "./uint256.cp";

// Transaction destination kind: Create (contract deployment) or Call(Address)
pub enum TxKindTag {
    Create,
    Call,
}

pub struct TxKind {
    pub tag: TxKindTag = .Create;
    pub target: Address = Address.ZERO;

    pub const CREATE: TxKind = TxKind{ tag: .Create, target: Address.ZERO };

    pub static fn create(): TxKind {
        return TxKind.CREATE;
    }

    pub static fn call(addr: Address): TxKind {
        return TxKind{ tag: .Call, target: addr };
    }

    pub static fn fromOption(addr: Address?): TxKind {
        if (a := addr) {
            return TxKind.call(a);
        }
        return TxKind.create();
    }

    pub fn isCreate(): bool {
        return _.tag == .Create;
    }

    pub fn isCall(): bool {
        return _.tag == .Call;
    }

    pub fn to(): Address? {
        return switch (_.tag) {
            .Create => null,
            .Call => _.target,
        };
    }

    pub fn eql(other: TxKind): bool {
        if (_.tag != other.tag) {
            return false;
        }
        if (_.tag == .Create) {
            return true;
        }
        return _.target.eql(other.target);
    }

    pub fn rlpEncode(alloc: std.mem.Allocator): ![]u8 {
        let out: std.ArrayListUnmanaged(u8) = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        switch (_.tag) {
            .Create => {
                out.append(alloc, 0x80)?;
            },
            .Call => {
                rlpEncodeBytes(&_.target.bytes, &out, alloc)?;
            },
        }
        return out.toOwnedSlice(alloc);
    }

    pub static fn rlpDecode(input: []const u8): !TxKind {
        const decoded = rlpDecodeBytes(input)?;
        if (decoded.payload.len == 0) {
            return TxKind.create();
        }
        if (decoded.payload.len == 20) {
            return TxKind.call(Address.fromSlice(decoded.payload)?);
        }
        return AlloyErr.InvalidTxKind;
    }
}

// Generic `Sealed<T>` wrapper caching the Keccak-256 hash alongside an immutable value (sealed.rs)
pub fn Sealed(comptime T: type): type {
    return struct {
        pub inner: T;
        pub seal_hash: B256;

        pub static fn newUnchecked(inner: T, seal_hash: B256): @This() {
            return @This(){ inner: inner, seal_hash: seal_hash };
        }

        pub fn hash(): B256 {
            return _.seal_hash;
        }

        pub fn intoInner(): T {
            return _.inner;
        }
    };
}

// Fast 64-bit hasher optimized for pre-hashed Ethereum fixed bytes (Address, B256, Selector)
pub struct FbHasher {
    pub state: u64 = 0xcbf29ce484222325;

    pub static fn init(): FbHasher {
        return FbHasher{};
    }

    pub static fn withSeed(seed: u64): FbHasher {
        return FbHasher{ state: seed ^ 0xcbf29ce484222325 };
    }

    pub fn write(*_, bytes: []const u8) {
        if (bytes.len >= 8) {
            // Fast-path mix of first 8 bytes (ideal for Keccak256 / Ethereum addresses)
            const word = std.mem.readInt(u64, bytes[0..8], .little);
            _.state = (_.state ^ word) *% 0x9e3779b97f4a7c15;
            if (bytes.len > 8) {
                _.state ^= fnv1a64(bytes[8..]);
            }
            return;
        }
        _.state ^= fnv1a64(bytes);
    }

    pub fn finish(): u64 {
        let x = _.state;
        x ^= x >> 30;
        x = x *% 0xbf58476d1ce4e5b9;
        x ^= x >> 27;
        x = x *% 0x94d049bb133111eb;
        x ^= x >> 31;
        return x;
    }
}

pub fn hashAddress(addr: Address): u64 {
    let h = FbHasher.init();
    h.write(&addr.bytes);
    return h.finish();
}

pub fn hashB256(val: B256): u64 {
    let h = FbHasher.init();
    h.write(&val.bytes);
    return h.finish();
}

pub fn hashSelector(sel: Selector): u64 {
    let h = FbHasher.init();
    h.write(&sel.bytes);
    return h.finish();
}

// Open-addressed hash map keyed by Ethereum `Address`
pub fn AddressMap(comptime V: type): type {
    return struct {
        pub const Entry = struct {
            pub key: Address = Address.ZERO;
            pub value: V = undefined;
            pub state: u8 = 0; // 0=empty, 1=occupied, 2=tombstone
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

        pub fn len(): usize {
            return _.count;
        }

        pub fn isEmpty(): bool {
            return _.count == 0;
        }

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
                    let idx = (hashAddress(k) as usize) & mask;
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

        pub fn put(*_, key: Address, value: V): !void {
            if (_.slots.len == 0) {
                _.grow(16)?;
            } else if ((_.count + _.tombstones + 1) * 4 >= _.slots.len * 3) {
                _.grow(_.slots.len * 2)?;
            }
            const mask = _.slots.len - 1;
            let idx = (hashAddress(key) as usize) & mask;
            let first_tomb: usize? = null;
            while (true) {
                const st = _.slots[idx].state;
                if (st == 0) {
                    const target = first_tomb orelse idx;
                    if (first_tomb != null) {
                        _.tombstones -= 1;
                    }
                    _.slots[target] = Entry{ key: key, value: value, state: 1 };
                    _.count += 1;
                    return;
                }
                if (st == 1 && _.slots[idx].key.eql(key)) {
                    _.slots[idx].value = value;
                    return;
                }
                if (st == 2 && first_tomb == null) {
                    first_tomb = idx;
                }
                idx = (idx + 1) & mask;
            }
        }

        pub fn get(key: Address): V? {
            if (_.slots.len == 0) { return null; }
            const mask = _.slots.len - 1;
            let idx = (hashAddress(key) as usize) & mask;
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

        pub fn contains(key: Address): bool {
            return _.get(key) != null;
        }

        pub fn remove(*_, key: Address): V? {
            if (_.slots.len == 0) { return null; }
            const mask = _.slots.len - 1;
            let idx = (hashAddress(key) as usize) & mask;
            let probes: usize = 0;
            while (probes < _.slots.len) {
                const st = _.slots[idx].state;
                if (st == 0) { return null; }
                if (st == 1 && _.slots[idx].key.eql(key)) {
                    const val = _.slots[idx].value;
                    _.slots[idx].state = 2;
                    _.count -= 1;
                    _.tombstones += 1;
                    return val;
                }
                idx = (idx + 1) & mask;
                probes += 1;
            }
            return null;
        }

        pub fn clear(*_) {
            let i: usize = 0;
            while (i < _.slots.len) {
                _.slots[i].state = 0;
                i += 1;
            }
            _.count = 0;
            _.tombstones = 0;
        }
    };
}

// Open-addressed hash map keyed by `B256`
pub fn B256Map(comptime V: type): type {
    return struct {
        pub const Entry = struct {
            pub key: B256 = B256.ZERO;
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
                    let idx = (hashB256(k) as usize) & mask;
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

        pub fn put(*_, key: B256, value: V): !void {
            if (_.slots.len == 0) {
                _.grow(16)?;
            } else if ((_.count + _.tombstones + 1) * 4 >= _.slots.len * 3) {
                _.grow(_.slots.len * 2)?;
            }
            const mask = _.slots.len - 1;
            let idx = (hashB256(key) as usize) & mask;
            let first_tomb: usize? = null;
            while (true) {
                const st = _.slots[idx].state;
                if (st == 0) {
                    const target = first_tomb orelse idx;
                    if (first_tomb != null) {
                        _.tombstones -= 1;
                    }
                    _.slots[target] = Entry{ key: key, value: value, state: 1 };
                    _.count += 1;
                    return;
                }
                if (st == 1 && _.slots[idx].key.eql(key)) {
                    _.slots[idx].value = value;
                    return;
                }
                if (st == 2 && first_tomb == null) {
                    first_tomb = idx;
                }
                idx = (idx + 1) & mask;
            }
        }

        pub fn get(key: B256): V? {
            if (_.slots.len == 0) { return null; }
            const mask = _.slots.len - 1;
            let idx = (hashB256(key) as usize) & mask;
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

        pub fn contains(key: B256): bool {
            return _.get(key) != null;
        }

        pub fn remove(*_, key: B256): V? {
            if (_.slots.len == 0) { return null; }
            const mask = _.slots.len - 1;
            let idx = (hashB256(key) as usize) & mask;
            let probes: usize = 0;
            while (probes < _.slots.len) {
                const st = _.slots[idx].state;
                if (st == 0) { return null; }
                if (st == 1 && _.slots[idx].key.eql(key)) {
                    const val = _.slots[idx].value;
                    _.slots[idx].state = 2;
                    _.count -= 1;
                    _.tombstones += 1;
                    return val;
                }
                idx = (idx + 1) & mask;
                probes += 1;
            }
            return null;
        }
    };
}

// Postgres NUMERIC / BYTEA binary encoding helpers for U256/Address/B256 (matching postgres.rs / sqlx.rs)
pub fn pgEncodeByteaHex(alloc: std.mem.Allocator, data: []const u8): ![]u8 {
    let out = unsafe { alloc.alloc(u8, 2 + data.len * 2) }?;
    out[0] = '\\';
    out[1] = 'x';
    const h = hexEncodePrefixed(alloc, data)?;
    defer { unsafe { alloc.free(h); } }
    @memcpy(out[2..], h[2..]);
    return out;
}

pub fn pgDecodeByteaHex(alloc: std.mem.Allocator, input: string): ![]u8 {
    if (input.len >= 2 && input[0] == '\\' && (input[1] == 'x' || input[1] == 'X')) {
        return hexDecode(alloc, input[2..]);
    }
    return hexDecode(alloc, input);
}
