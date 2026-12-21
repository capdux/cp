// Source: cp/lib/intern/intern.cp (StringInterner & StringBiMap Engine)
// Pure CP zero-C-dependency string interning pool (chunked Arena + HashMap -> u32 SymbolId)
// and strict 1:1 bidirectional unique string map (StringBiMap).

const std = @import("std");
import { ManagedVec, ManagedStringMap } from "cap:col";

/// Error set for string interning and bidirectional map operations.
pub err InternError {
    InvalidSymbolId,
    KeyAlreadyExists,
    ValueAlreadyExists,
    OutOfMemory,
}

/// Compact 32-bit symbol identifier produced by `StringInterner`.
pub type SymbolId = u32;

const DEFAULT_CHUNK_SIZE: usize = 4096;

/// High-performance string interning pool backed by pointer-stable Arena chunks
/// and a hash index mapping unique strings to compact `u32` `SymbolId` values.
pub struct StringInterner {
    alloc: std.mem.Allocator;
    chunks: ManagedVec<[]u8>;
    cur_chunk_used: usize = 0;
    entries: ManagedVec<string>;
    map: ManagedStringMap<SymbolId>;
    total_bytes: usize = 0;

    /// Initialize an empty `StringInterner` (zero heap allocation until first `intern`).
    pub static fn init(alloc: std.mem.Allocator): StringInterner {
        return StringInterner{
            alloc: alloc,
            chunks: ManagedVec<[]u8>.init(alloc),
            cur_chunk_used: 0,
            entries: ManagedVec<string>.init(alloc),
            map: ManagedStringMap<SymbolId>.init(alloc),
            total_bytes: 0,
        };
    }

    /// Release all Arena chunks, entry table, and hash index storage.
    pub fn deinit(*_) {
        _.map.deinit();
        _.entries.deinit();
        for (chunk of _.chunks.items) {
            if (chunk.len > 0) {
                unsafe { _.alloc.free(chunk); }
            }
        }
        _.chunks.deinit();
        _.cur_chunk_used = 0;
        _.total_bytes = 0;
    }

    /// Intern `s`, returning its existing `SymbolId` if already present or
    /// copying `s` into the Arena and assigning the next sequential `SymbolId`.
    pub fn intern(*_, s: string): SymbolId ! InternError {
        if (existing := _.map.get(s)) {
            return existing;
        }
        if (_.entries.items.len >= std.math.maxInt(u32)) {
            return InternError.OutOfMemory;
        }

        let stored: string = "";
        if (s.len > 0) {
            let need_new_chunk = true;
            if (_.chunks.items.len > 0) {
                const last_chunk = _.chunks.items[_.chunks.items.len - 1];
                if (last_chunk.len - _.cur_chunk_used >= s.len) {
                    need_new_chunk = false;
                }
            }
            if (need_new_chunk) {
                const chunk_cap = if (s.len > DEFAULT_CHUNK_SIZE) s.len else DEFAULT_CHUNK_SIZE;
                const new_chunk = unsafe { _.alloc.alloc(u8, chunk_cap) } catch return InternError.OutOfMemory;
                _.chunks.push(new_chunk) catch {
                    unsafe { _.alloc.free(new_chunk); }
                    return InternError.OutOfMemory;
                };
                _.cur_chunk_used = 0;
            }
            const active_chunk: []u8 = _.chunks.items[_.chunks.items.len - 1];
            const start = _.cur_chunk_used;
            const end = start + s.len;
            @memcpy(active_chunk[start..end], s);
            _.cur_chunk_used = end;
            stored = active_chunk[start..end];
        }

        const id: SymbolId = u32(_.entries.items.len);
        _.entries.push(stored) catch return InternError.OutOfMemory;
        _.map.put(stored, id) catch {
            * = _.entries.pop();
            return InternError.OutOfMemory;
        };
        _.total_bytes += s.len;
        return id;
    }

    /// Read-only lookup returning the `SymbolId` for `s`, or `null` if not interned.
    pub fn lookup(s: string): SymbolId? {
        return _.map.get(s);
    }

    /// Resolve `id` back to its interned `string` slice (zero-copy),
    /// returning `InternError.InvalidSymbolId` if `id` is out of bounds.
    pub fn resolve(id: SymbolId): string ! InternError {
        const idx = usize(id);
        if (idx >= _.entries.items.len) {
            return InternError.InvalidSymbolId;
        }
        return _.entries.items[idx];
    }

    /// Resolve `id` back to its interned `string` slice, or `null` if out of bounds.
    pub fn resolveOpt(id: SymbolId): string? {
        const idx = usize(id);
        if (idx >= _.entries.items.len) {
            return null;
        }
        return _.entries.items[idx];
    }

    /// Return the number of unique interned strings.
    pub fn count(): usize {
        return _.entries.items.len;
    }

    /// Return the total deduplicated byte count of all unique interned strings.
    pub fn totalBytes(): usize {
        return _.total_bytes;
    }
}

/// Strict 1:1 bidirectional unique string map (`key <-> val`).
/// Owns independent heap copies of all stored keys and values.
pub struct StringBiMap {
    alloc: std.mem.Allocator;
    forward: ManagedStringMap<[]u8>;
    backward: ManagedStringMap<[]u8>;

    /// Initialize an empty `StringBiMap`.
    pub static fn init(alloc: std.mem.Allocator): StringBiMap {
        return StringBiMap{
            alloc: alloc,
            forward: ManagedStringMap<[]u8>.init(alloc),
            backward: ManagedStringMap<[]u8>.init(alloc),
        };
    }

    /// Release all owned key/value strings and hash tables.
    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.forward.slotCount()) : (i += 1) {
            if (_.forward.isOccupied(i)) {
                unsafe { _.alloc.free(_.forward.valueAt(i)); }
            }
        }
        let j: usize = 0;
        while (j < _.backward.slotCount()) : (j += 1) {
            if (_.backward.isOccupied(j)) {
                unsafe { _.alloc.free(_.backward.valueAt(j)); }
            }
        }
        _.forward.deinit();
        _.backward.deinit();
    }

    /// Insert a strict 1:1 `(key, val)` mapping.
    /// Returns `KeyAlreadyExists` if `key` is already bound to a different value,
    /// or `ValueAlreadyExists` if `val` is already bound to a different key.
    pub fn insert(*_, key: string, val: string): void ! InternError {
        if (existing_val := _.forward.get(key)) {
            if (std.mem.eql(u8, existing_val, val)) {
                return;
            }
            return InternError.KeyAlreadyExists;
        }
        if (_.backward.contains(val)) {
            return InternError.ValueAlreadyExists;
        }

        const owned_k = unsafe { _.alloc.dupe(u8, key) } catch return InternError.OutOfMemory;
        const owned_v = unsafe { _.alloc.dupe(u8, val) } catch {
            unsafe { _.alloc.free(owned_k); }
            return InternError.OutOfMemory;
        };

        _.forward.put(key, owned_v) catch {
            unsafe {
                _.alloc.free(owned_k);
                _.alloc.free(owned_v);
            }
            return InternError.OutOfMemory;
        };
        _.backward.put(val, owned_k) catch {
            if (rem_v := _.forward.fetchRemove(key)) {
                unsafe { _.alloc.free(rem_v); }
            }
            unsafe { _.alloc.free(owned_k); }
            return InternError.OutOfMemory;
        };
    }

    /// Atomically remove any existing association for `key` or `val` and
    /// establish the new 1:1 mapping `key <-> val`.
    pub fn forcePut(*_, key: string, val: string): void ! InternError {
        if (existing_val := _.forward.get(key)) {
            if (std.mem.eql(u8, existing_val, val)) {
                return;
            }
        }

        const owned_k = unsafe { _.alloc.dupe(u8, key) } catch return InternError.OutOfMemory;
        const owned_v = unsafe { _.alloc.dupe(u8, val) } catch {
            unsafe { _.alloc.free(owned_k); }
            return InternError.OutOfMemory;
        };

        * = _.removeByKey(key);
        * = _.removeByVal(val);

        _.forward.put(key, owned_v) catch {
            unsafe {
                _.alloc.free(owned_k);
                _.alloc.free(owned_v);
            }
            return InternError.OutOfMemory;
        };
        _.backward.put(val, owned_k) catch {
            if (rem_v := _.forward.fetchRemove(key)) {
                unsafe { _.alloc.free(rem_v); }
            }
            unsafe { _.alloc.free(owned_k); }
            return InternError.OutOfMemory;
        };
    }

    /// Look up the value associated with `key`, or `null` if absent.
    pub fn getByKey(key: string): string? {
        if (v := _.forward.get(key)) {
            return v;
        }
        return null;
    }

    /// Look up the key associated with `val`, or `null` if absent.
    pub fn getByVal(val: string): string? {
        if (k := _.backward.get(val)) {
            return k;
        }
        return null;
    }

    /// Remove the mapping for `key` and its reverse `val` entry.
    /// Returns `true` if a mapping was removed.
    pub fn removeByKey(*_, key: string): bool {
        if (v := _.forward.fetchRemove(key)) {
            defer unsafe { _.alloc.free(v); }
            if (k := _.backward.fetchRemove(v)) {
                unsafe { _.alloc.free(k); }
            }
            return true;
        }
        return false;
    }

    /// Remove the mapping for `val` and its forward `key` entry.
    /// Returns `true` if a mapping was removed.
    pub fn removeByVal(*_, val: string): bool {
        if (k := _.backward.fetchRemove(val)) {
            defer unsafe { _.alloc.free(k); }
            if (v := _.forward.fetchRemove(k)) {
                unsafe { _.alloc.free(v); }
            }
            return true;
        }
        return false;
    }

    /// Return the number of 1:1 pairs in the map.
    pub fn len(): usize {
        return _.forward.count();
    }

    /// Return `true` if `key` exists in the map.
    pub fn containsKey(key: string): bool {
        return _.forward.contains(key);
    }

    /// Return `true` if `val` exists in the map.
    pub fn containsVal(val: string): bool {
        return _.backward.contains(val);
    }
}
