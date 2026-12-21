// Token storage layer: SeaHash scope hashing, 64-bit bloom filter, MemoryStorage & DiskStorage

const std = @import("std");
import { OwnedBytes } from "cap:col";

import { strEq } from "cap:ascii";
import { OAuthErr } from "./error.cp";
import { TokenInfo } from "./types.cp";
import { appendJsonEscapedString, jsonGetField, normalizeScopes, parseJsonValue, readFileBytes, writeFileBytes } from "./helper.cp";

fn diffuse64(x_in: u64): u64 {
    let x = x_in *% 0x6eed0e9da4d94a4f;
    const a = x >> 32;
    const b = x >> 60;
    x ^= a >> @as(u6, @intCast(b));
    x *%= 0x6eed0e9da4d94a4f;
    return x;
}

fn readLeU64(bytes: []const u8): u64 {
    let acc: u64 = 0;
    let i: usize = 0;
    while (i < bytes.len) : (i += 1) acc |= (@as(u64, bytes[i])) << @as(u6, @intCast(i * 8));
    return acc;
}

/// Computes the 64-bit SeaHash digest of `buf` (matches upstream `seahash::hash`).
pub fn seahash64(buf: []const u8): u64 {
    let a: u64 = 0x16f11fe89b0d677c;
    let b: u64 = 0xb480a793d8e6c86c;
    let c: u64 = 0x6fe2e5aaf078ebc9;
    let d: u64 = 0x14f994a4c5259381;

    let pos: usize = 0;
    while (pos + 8 <= buf.len) : (pos += 8) {
        const next_a = diffuse64(a ^ readLeU64(buf[pos .. pos + 8]));
        a = b; b = c; c = d; d = next_a;
    }
    if (pos < buf.len) {
        const next_a = diffuse64(a ^ readLeU64(buf[pos..]));
        a = b; b = c; c = d; d = next_a;
    }
    return diffuse64((a ^ b ^ c ^ d) ^ @as(u64, buf.len));
}

/// Order-independent fingerprint of a set of scopes.
pub struct ScopeHash {
    value: u64 = 0,
    fn eql(other: ScopeHash): bool { return _.value == other.value; }
}

pub type TokenHash = ScopeHash;

/// Bloom filter response when testing subset membership.
pub enum FilterResponse: u8 { Maybe, No }

/// 64-bit bloom filter with 4 hash functions (4 x 6-bit chunks from SeaHash).
pub struct ScopeFilter {
    bits: u64 = 0,

    fn isSubsetOf(other: ScopeFilter): FilterResponse {
        return if ((_.bits & other.bits) == _.bits) .Maybe else .No;
    }

    fn eql(other: ScopeFilter): bool { return _.bits == other.bits; }
}

/// A set of scopes with precomputed order-independent ScopeHash and 64-bit ScopeFilter.
pub struct ScopeSet {
    hash: ScopeHash = ScopeHash{},
    filter: ScopeFilter = ScopeFilter{},
    scopes: []const ([]const u8) = [],

    static fn accumulateScope(h_acc: *u64, f_acc: *u64, scope: []const u8) {
        const h = seahash64(scope);
        let i: u6 = 0;
        while (i < 4) : (i += 1) {
            const bit_idx: u6 = @intCast((h >> (i * 6)) & 0x3F);
            f_acc.* |= (@as(u64, 1) << bit_idx);
        }
        h_acc.* ^= h;
    }

    static fn fromScopes(scopes: []const ([]const u8)): ScopeSet {
        let h_acc: u64 = 0;
        let f_acc: u64 = 0;
        for (s of scopes) ScopeSet.accumulateScope(*h_acc, *f_acc, s);
        return ScopeSet{ hash: ScopeHash{ value: h_acc }, filter: ScopeFilter{ bits: f_acc }, scopes: scopes };
    }

    static fn fromOwnedScopes(scopes: []const ([]u8)): ScopeSet {
        let h_acc: u64 = 0;
        let f_acc: u64 = 0;
        for (s of scopes) ScopeSet.accumulateScope(*h_acc, *f_acc, s);
        return ScopeSet{ hash: ScopeHash{ value: h_acc }, filter: ScopeFilter{ bits: f_acc }, scopes: [] };
    }
}

/// A single stored token entry with its associated scopes, hash, and bloom filter.
pub struct JsonTokenEntry {
    scopes: [][]u8 = [],
    token: TokenInfo = TokenInfo{},
    hash: ScopeHash = ScopeHash{},
    filter: ScopeFilter = ScopeFilter{},

    static fn init(alloc: std.mem.Allocator, scopes: []const ([]const u8), token: TokenInfo, hash: ScopeHash, filter: ScopeFilter): JsonTokenEntry! {
        let owned = unsafe { alloc.alloc([]u8, scopes.len) }?;
        let filled: usize = 0;
        errdefer { for (k of 0..filled) unsafe { alloc.free(owned[k]); } unsafe { alloc.free(owned); } }
        for (s of scopes) { owned[filled] = unsafe { alloc.dupe(u8, s) }?; filled += 1; }
        return JsonTokenEntry{ scopes: owned, token: token.clone(alloc)?, hash: hash, filter: filter };
    }

    fn containsAllScopes(requested: []const ([]const u8)): bool {
        for (req of requested) {
            let found: bool = false;
            for (owned of _.scopes) {
                if (strEq(owned, req)) { found = true; break; }
            }
            if (!found) return false;
        }
        return true;
    }

    fn toJson(alloc: std.mem.Allocator): ([]u8)! {
        let buf = OwnedBytes.init(alloc);
        buf.appendSlice("{\"scopes\":[")?;
        for (i of 0.._.scopes.len) {
            if (i > 0) buf.appendByte(',')?;
            appendJsonEscapedString(alloc, *buf, _.scopes[i])?;
        }
        buf.appendSlice("],\"token\":")?;
        const tok_json = _.token.toJson(alloc)?;
        defer { unsafe { alloc.free(tok_json); } }
        buf.appendSlice(tok_json)?;
        buf.appendByte('}')?;
        return buf.toOwnedSlice(alloc);
    }

    static fn fromJsonValue(alloc: std.mem.Allocator, val: std.json.Value): JsonTokenEntry! {
        if (val != .object) return OAuthErr.StorageError;
        const scopes_val = jsonGetField(val, "scopes") ?? return OAuthErr.StorageError;
        const scopes_arr = switch (scopes_val) { .array a => a.items, else => return OAuthErr.StorageError };
        const tok_val = jsonGetField(val, "token") ?? return OAuthErr.StorageError;

        let owned = unsafe { alloc.alloc([]u8, scopes_arr.len) }?;
        let filled: usize = 0;
        errdefer { for (k of 0..filled) unsafe { alloc.free(owned[k]); } unsafe { alloc.free(owned); } }
        for (item of scopes_arr) {
            const s = switch (item) { .string str => str, else => return OAuthErr.StorageError };
            owned[filled] = unsafe { alloc.dupe(u8, s) }?;
            filled += 1;
        }
        let tok = TokenInfo.fromJsonValue(alloc, tok_val)?;
        errdefer tok.deinit(alloc);
        const ss = ScopeSet.fromOwnedScopes(owned);
        return JsonTokenEntry{ scopes: owned, token: tok, hash: ss.hash, filter: ss.filter };
    }

    fn deinit(*_, alloc: std.mem.Allocator) {
        for (s of _.scopes) unsafe { alloc.free(s); }
        if (_.scopes.len > 0) unsafe { alloc.free(_.scopes); }
        _.scopes = [];
        _.token.deinit(alloc);
    }
}

/// In-memory collection of cached tokens indexed by ScopeHash with bloom-filter superset lookup.
pub struct JsonTokens {
    entries: std.ArrayList(JsonTokenEntry) = std.ArrayList(JsonTokenEntry).empty,

    static fn init(): JsonTokens { return JsonTokens{}; }
    fn len(): usize { return _.entries.items.len; }

    fn get(alloc: std.mem.Allocator, scope_set: ScopeSet): (TokenInfo?)! {
        for (entry of _.entries.items) {
            if (entry.hash.eql(scope_set.hash)) return entry.token.clone(alloc)?;
        }
        for (entry of _.entries.items) {
            if (scope_set.filter.isSubsetOf(entry.filter) == .Maybe && entry.containsAllScopes(scope_set.scopes)) {
                return entry.token.clone(alloc)?;
            }
        }
        return null;
    }

    fn set(*_, alloc: std.mem.Allocator, scope_set: ScopeSet, token: TokenInfo): ! {
        for (*entry of _.entries.items) {
            if (entry.hash.eql(scope_set.hash)) {
                const cloned = token.clone(alloc)?;
                entry.token.deinit(alloc);
                entry.token = cloned;
                return;
            }
        }
        _.entries.append(alloc, JsonTokenEntry.init(alloc, scope_set.scopes, token, scope_set.hash, scope_set.filter)?)?;
    }

    fn remove(*_, alloc: std.mem.Allocator, scope_set: ScopeSet): bool {
        for (i of 0.._.entries.items.len) {
            if (_.entries.items[i].hash.eql(scope_set.hash)) {
                _.entries.items[i].deinit(alloc);
                * = _.entries.orderedRemove(i);
                return true;
            }
        }
        return false;
    }

    fn invalidateExpired(*_, alloc: std.mem.Allocator, now_unix_sec: i64): usize {
        let evicted: usize = 0;
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (_.entries.items[i].token.isExpiredAt(now_unix_sec)) {
                _.entries.items[i].deinit(alloc);
                * = _.entries.orderedRemove(i);
                evicted += 1;
            } else {
                i += 1;
            }
        }
        return evicted;
    }

    fn clear(*_, alloc: std.mem.Allocator) {
        for (*e of _.entries.items) e.deinit(alloc);
        _.entries.clearRetainingCapacity();
    }

    fn toJson(alloc: std.mem.Allocator): ([]u8)! {
        let buf = OwnedBytes.init(alloc);
        buf.appendByte('[')?;
        for (i of 0.._.entries.items.len) {
            if (i > 0) buf.appendByte(',')?;
            const ej = _.entries.items[i].toJson(alloc)?;
            defer { unsafe { alloc.free(ej); } }
            buf.appendSlice(ej)?;
        }
        buf.appendByte(']')?;
        return buf.toOwnedSlice();
    }

    static fn fromJson(alloc: std.mem.Allocator, json_bytes: []const u8): JsonTokens! {
        let arena = std.heap.ArenaAllocator.init(alloc);
        defer arena.deinit();
        const root = parseJsonValue(arena.allocator(), json_bytes) catch return OAuthErr.StorageError;
        const arr = switch (root) { .array a => a.items, else => return OAuthErr.StorageError };
        let out = JsonTokens.init();
        errdefer out.deinit(alloc);
        for (item of arr) out.entries.append(alloc, JsonTokenEntry.fromJsonValue(alloc, item)?)?;
        return out;
    }

    fn deinit(*_, alloc: std.mem.Allocator) {
        for (*e of _.entries.items) e.deinit(alloc);
        _.entries.deinit(alloc);
    }
}

/// In-memory token storage backend.
pub struct MemoryStorage {
    tokens: JsonTokens = JsonTokens.init(),

    static fn init(): MemoryStorage { return MemoryStorage{}; }
    fn get(alloc: std.mem.Allocator, scopes: []const ([]const u8)): (TokenInfo?)! { return _.tokens.get(alloc, ScopeSet.fromScopes(scopes)); }
    fn set(*_, alloc: std.mem.Allocator, scopes: []const ([]const u8), token: TokenInfo): ! { return _.tokens.set(alloc, ScopeSet.fromScopes(scopes), token); }
    fn remove(*_, alloc: std.mem.Allocator, scopes: []const ([]const u8)): bool { return _.tokens.remove(alloc, ScopeSet.fromScopes(scopes)); }
    fn invalidateExpired(*_, alloc: std.mem.Allocator, now_unix_sec: i64): usize { return _.tokens.invalidateExpired(alloc, now_unix_sec); }
    fn len(): usize { return _.tokens.len(); }
    fn clear(*_, alloc: std.mem.Allocator) { _.tokens.clear(alloc); }
    fn deinit(*_, alloc: std.mem.Allocator) { _.tokens.deinit(alloc); }
}

/// File-backed persistent token storage (JSON array on disk, matching upstream DiskStorage).
pub struct DiskStorage {
    tokens: JsonTokens = JsonTokens.init(),
    filename: []u8 = [],

    static fn open(alloc: std.mem.Allocator, path: []const u8): DiskStorage! {
        const path_copy = unsafe { alloc.dupe(u8, path) }?;
        errdefer { unsafe { alloc.free(path_copy); } }
        let tokens = JsonTokens.init();
        if (bytes := readFileBytes(alloc, path) catch null) {
            defer { unsafe { alloc.free(bytes); } }
            if (bytes.len > 0) tokens = JsonTokens.fromJson(alloc, bytes)?;
        }
        return DiskStorage{ tokens: tokens, filename: path_copy };
    }

    fn get(alloc: std.mem.Allocator, scopes: []const ([]const u8)): (TokenInfo?)! {
        return _.tokens.get(alloc, ScopeSet.fromScopes(scopes));
    }

    fn set(*_, alloc: std.mem.Allocator, scopes: []const ([]const u8), token: TokenInfo): ! {
        _.tokens.set(alloc, ScopeSet.fromScopes(scopes), token)?;
        const serialized = _.tokens.toJson(alloc)?;
        defer { unsafe { alloc.free(serialized); } }
        writeFileBytes(_.filename, serialized)?;
    }

    fn remove(*_, alloc: std.mem.Allocator, scopes: []const ([]const u8)): ! {
        if (_.tokens.remove(alloc, ScopeSet.fromScopes(scopes))) {
            const serialized = _.tokens.toJson(alloc)?;
            defer { unsafe { alloc.free(serialized); } }
            writeFileBytes(_.filename, serialized)?;
        }
    }

    fn len(): usize { return _.tokens.len(); }

    fn deinit(*_, alloc: std.mem.Allocator) {
        _.tokens.deinit(alloc);
        if (_.filename.len > 0) unsafe { alloc.free(_.filename); }
        _.filename = [];
    }
}

pub enum TokenStorageKind: u8 { Memory, Disk }

/// Unified token storage facade used by `Authenticator`.
pub struct TokenStorage {
    kind: TokenStorageKind = .Memory,
    memory: MemoryStorage = MemoryStorage.init(),
    disk: DiskStorage = DiskStorage{},

    static fn initMemory(): TokenStorage { return TokenStorage{ kind: .Memory }; }
    static fn initDisk(alloc: std.mem.Allocator, path: []const u8): TokenStorage! {
        return TokenStorage{ kind: .Disk, disk: DiskStorage.open(alloc, path)? };
    }

    fn get(alloc: std.mem.Allocator, scopes: []const ([]const u8)): (TokenInfo?)! {
        const norm = normalizeScopes(alloc, scopes)?;
        defer { unsafe { alloc.free(norm); } }
        return switch (_.kind) { .Memory => _.memory.get(alloc, norm), .Disk => _.disk.get(alloc, norm) };
    }

    fn set(*_, alloc: std.mem.Allocator, scopes: []const ([]const u8), token: TokenInfo): ! {
        const norm = normalizeScopes(alloc, scopes)?;
        defer { unsafe { alloc.free(norm); } }
        switch (_.kind) { .Memory => _.memory.set(alloc, norm, token)?, .Disk => _.disk.set(alloc, norm, token)? }
    }

    fn invalidate(*_, alloc: std.mem.Allocator, scopes: []const ([]const u8)): ! {
        const norm = normalizeScopes(alloc, scopes)?;
        defer { unsafe { alloc.free(norm); } }
        switch (_.kind) { .Memory => { * = _.memory.remove(alloc, norm); }, .Disk => _.disk.remove(alloc, norm)? }
    }

    fn len(): usize { return switch (_.kind) { .Memory => _.memory.len(), .Disk => _.disk.len() }; }

    fn deinit(*_, alloc: std.mem.Allocator) {
        switch (_.kind) { .Memory => _.memory.deinit(alloc), .Disk => _.disk.deinit(alloc) }
    }
}
