// Suffix-sharing LRU hash registry for minimal FST construction.
// Mirrors fst/src/raw/registry.rs and registry_minimal.rs.
const std = @import("std");
import { CompiledAddr, NONE_ADDRESS } from "./types.cp";
import { BuilderNode } from "./node.cp";

/// A single cached entry in the FST node registry.
pub struct RegistryCell {
    pub addr: CompiledAddr,
    pub node: BuilderNode,

    pub static fn empty(): RegistryCell {
        return RegistryCell {
            addr: NONE_ADDRESS,
            node: BuilderNode.init(),
        };
    }

    pub fn isNone(): bool {
        return _.addr == NONE_ADDRESS;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.node.deinit(alloc);
    }
}

/// Result of looking up a `BuilderNode` in the `Registry`.
pub enum RegistryEntryKind {
    Found,
    NotFound,
    Rejected,
}

pub struct RegistryEntry {
    pub kind: RegistryEntryKind,
    pub addr: CompiledAddr,
    pub slot_index: usize,

    pub fn isFound(): bool {
        return _.kind == .Found;
    }
}

/// Fixed-size set-associative LRU cache mapping equivalent `BuilderNode`s to their `CompiledAddr`.
/// Equivalent suffixes share a single compiled node in the binary FST, achieving dramatic compression.
pub struct Registry {
    pub alloc: std.mem.Allocator,
    pub table: []RegistryCell,
    pub table_size: usize,
    pub mru_size: usize,
    pub hits: usize,
    pub misses: usize,

    /// Create a registry with `table_size` buckets and `mru_size` associative slots per bucket.
    pub static fn init(alloc: std.mem.Allocator, table_size: usize, mru_size: usize): !Registry {
        const total = table_size * mru_size;
        let table = try unsafe { alloc.alloc(RegistryCell, total) };
        for (i of 0..total) {
            table[i] = RegistryCell.empty();
        }
        return Registry {
            alloc: alloc,
            table: table,
            table_size: table_size,
            mru_size: mru_size,
            hits: 0,
            misses: 0,
        };
    }

    pub fn deinit(*_) {
        for (i of 0.._.table.len) {
            _.table[i].deinit(_.alloc);
        }
        if (_.table.len > 0) {
            unsafe { _.alloc.free(_.table); }
        }
        _.table = &.{};
        _.table_size = 0;
        _.mru_size = 0;
    }

    /// Look up `bnode` in the cache.
    /// If found, promotes it in the MRU bucket and returns `.Found` with its `CompiledAddr`.
    /// Otherwise returns `.NotFound` with the victim `slot_index` where the newly compiled node can be stored.
    pub fn entry(*_, bnode: *const BuilderNode): RegistryEntry {
        if (_.table.len == 0 || _.table_size == 0 || _.mru_size == 0) {
            _.misses += 1;
            return RegistryEntry {
                kind: .Rejected,
                addr: NONE_ADDRESS,
                slot_index: 0,
            };
        }
        const bucket: usize = @intCast(bnode.hashVal() % @as(u64, _.table_size));
        const base = bucket * _.mru_size;

        if (_.mru_size == 1) {
            if (!_.table[base].isNone() && _.table[base].node.eql(bnode)) {
                _.hits += 1;
                return RegistryEntry {
                    kind: .Found,
                    addr: _.table[base].addr,
                    slot_index: base,
                };
            }
            _.misses += 1;
            return RegistryEntry {
                kind: .NotFound,
                addr: NONE_ADDRESS,
                slot_index: base,
            };
        }

        // Search associative bucket
        for (k of 0.._.mru_size) {
            const idx = base + k;
            if (!_.table[idx].isNone() && _.table[idx].node.eql(bnode)) {
                const found_addr = _.table[idx].addr;
                // Promote to front (swap with base)
                if (k > 0) {
                    const tmp = _.table[base];
                    _.table[base] = _.table[idx];
                    _.table[idx] = tmp;
                }
                _.hits += 1;
                return RegistryEntry {
                    kind: .Found,
                    addr: found_addr,
                    slot_index: base,
                };
            }
        }

        // Not found: shift bucket right by 1 to evict LRU slot, freeing `base` for insertion
        const last_idx = base + _.mru_size - 1;
        let victim = _.table[last_idx];
        let j = _.mru_size - 1;
        while (j > 0) {
            _.table[base + j] = _.table[base + j - 1];
            j -= 1;
        }
        _.table[base] = victim;
        _.misses += 1;
        return RegistryEntry {
            kind: .NotFound,
            addr: NONE_ADDRESS,
            slot_index: base,
        };
    }

    /// Stores a compiled `bnode` and its `addr` at `slot_index` returned by `entry()`.
    pub fn insertAt(*_, slot_index: usize, bnode: *const BuilderNode, addr: CompiledAddr): !void {
        if (slot_index >= _.table.len) return;
        try _.table[slot_index].node.cloneFrom(_.alloc, bnode);
        _.table[slot_index].addr = addr;
    }

    /// Clears all cached entries while keeping allocated table memory.
    pub fn clear(*_) {
        for (i of 0.._.table.len) {
            _.table[i].addr = NONE_ADDRESS;
            _.table[i].node.clear();
        }
        _.hits = 0;
        _.misses = 0;
    }

    pub fn hitCount(): usize {
        return _.hits;
    }

    pub fn missCount(): usize {
        return _.misses;
    }
}
