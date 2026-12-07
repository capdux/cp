// packages/unicode-normalization-alignments/src/perfect_hash.cp — Minimal perfect hash lookups
import { CompKv, DecompKv } from "./tables_types.cp";

fn myHash(key: u32, salt: u32, n: usize): usize {
    const y1: u32 = (key +% salt) *% 2654435769;
    const y: u32 = y1 ^ (key *% 0x31415926);
    return @intCast((@as(u64, y) * @as(u64, n)) >> 32);
}

/// Minimal perfect hash lookup for packed 24-bit key + 8-bit value tables.
pub fn mphLookupU8(x: u32, salt: []const u16, kv: []const u32, default_val: u8): u8 {
    const s: u32 = @as(u32, salt[myHash(x, 0, salt.len)]);
    const key_val: u32 = kv[myHash(x, s, salt.len)];
    if (x == (key_val >> 8)) {
        return @intCast(key_val & 0xFF);
    }
    return default_val;
}

/// Minimal perfect hash lookup for boolean key-set tables.
pub fn mphLookupBool(x: u32, salt: []const u16, kv: []const u32): bool {
    const s: u32 = @as(u32, salt[myHash(x, 0, salt.len)]);
    const key_val: u32 = kv[myHash(x, s, salt.len)];
    return x == key_val;
}

/// Minimal perfect hash lookup for BMP composition `(u32 -> u21)` tables.
pub fn mphLookupComp(x: u32, salt: []const u16, kv: []const CompKv): u21? {
    const s: u32 = @as(u32, salt[myHash(x, 0, salt.len)]);
    const entry = kv[myHash(x, s, salt.len)];
    if (x == entry.key) {
        return entry.val;
    }
    return null;
}

/// Minimal perfect hash lookup for decomposition `(u32 -> []const u21)` tables.
pub fn mphLookupDecomp(x: u32, salt: []const u16, kv: []const DecompKv, pool: []const u21): ([]const u21)? {
    const s: u32 = @as(u32, salt[myHash(x, 0, salt.len)]);
    const entry = kv[myHash(x, s, salt.len)];
    if (x == entry.key) {
        const start: usize = @as(usize, entry.start);
        const count: usize = @as(usize, entry.len);
        return pool[start .. start + count];
    }
    return null;
}
