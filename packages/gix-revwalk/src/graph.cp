// Revision-walking `Graph<T>` with ODB lookup fallback + optional `gix-commitgraph` acceleration.
// Ported 1:1 from `gix-revwalk/src/graph/mod.rs`.

const std = @import("std");
import {
    Kind as HashKind,
    Oid,
    ObjectId,
} from "gix-hash";
import { Graph as CommitGraph } from "gix-commitgraph";
import {
    SecondsSinceUnixEpoch,
    RevwalkError,
    Commit,
    LazyCommit,
    LazyBacking,
    CacheEntry,
} from "./commit.cp";

/// Object kind returned by an `ObjectFinder`.
export enum ObjectKind {
    Commit,
    Tree,
    Blob,
    Tag,
}

/// Found raw object metadata returned by `ObjectFinder`.
export struct FoundObject {
    pub kind: ObjectKind,
    pub object_hash: HashKind,
}

/// Callback signature for locating a raw git object by `Oid`, filling `buf` with its bytes.
/// Returns `FoundObject` if present, `null` if missing.
export type FindObjectFn = fn (*anyopaque, Oid, *std.ArrayList(u8), std.mem.Allocator): FoundObject?;

/// Pluggable object-database lookup handle (mirrors `Box<dyn gix_object::Find>`).
export struct ObjectFinder {
    pub ctx: *anyopaque,
    pub find_fn: FindObjectFn,

    /// Default finder that always reports objects as missing (useful when commit-graph covers all commits).
    pub static fn empty(): ObjectFinder {
        let dummy: u8 = 0;
        return ObjectFinder {
            ctx: unsafe { @ptrCast(&dummy) },
            find_fn: emptyFindFn,
        };
    }

    pub fn tryFind(id: Oid, buf: *std.ArrayList(u8), alloc: std.mem.Allocator): FoundObject? {
        return _.find_fn(_.ctx, id, buf, alloc);
    }
}

fn emptyFindFn(_ctx: *anyopaque, _id: Oid, _buf: *std.ArrayList(u8), _alloc: std.mem.Allocator): FoundObject? {
    return null;
}

/// HashMap context for `ObjectId` keys.
export struct ObjectIdContext {
    pub fn hash(_: ObjectIdContext, key: ObjectId): u64 {
        return key.asOid().hash();
    }

    pub fn eql(_: ObjectIdContext, a: ObjectId, b: ObjectId): bool {
        return a.asOid().eql(b.asOid());
    }
}

/// Mapping from `ObjectId` to arbitrary per-commit traversal state `T`.
/// Mirrors `gix_revwalk::graph::IdMap<T>`.
export fn IdMap(comptime T: type): type {
    return std.HashMapUnmanaged(ObjectId, T, ObjectIdContext, 80);
}

/// Result of `Graph.tryLookup()`.
export union(enum) TryLookupResult {
    ok: LazyCommit?,
    err: RevwalkError,
}

/// Result of `Graph.lookup()`.
export union(enum) LookupResult {
    ok: LazyCommit,
    err: RevwalkError,
}

/// Internal lookup helper: checks `cache` first, then falls back to `objects.tryFind`.
fn tryLookupRaw(
    id: Oid,
    objects: ObjectFinder,
    cache: (*CommitGraph)?,
    buf: *std.ArrayList(u8),
    alloc: std.mem.Allocator,
): TryLookupResult {
    if (cg := cache) {
        if (pos := cg.lookup(id)) {
            return TryLookupResult {
                ok: LazyCommit {
                    object_hash: id.kind(),
                    backing: LazyBacking {
                        commit_graph: CacheEntry { cache: cg, pos: pos },
                    },
                },
            };
        }
    }
    buf.clearRetainingCapacity();
    if (found := objects.tryFind(id, buf, alloc)) {
        if (found.kind == ObjectKind.Commit) {
            return TryLookupResult {
                ok: LazyCommit {
                    object_hash: found.object_hash,
                    backing: LazyBacking { raw_bytes: buf.items },
                },
            };
        }
    }
    return TryLookupResult { ok: null };
}

/// A graph of commits associating arbitrary per-commit traversal data `T` with each seen commit ID.
/// Mirrors `gix_revwalk::Graph<T>`.
export fn Graph(comptime T: type): type {
    return struct {
        pub find: ObjectFinder,
        pub cache: (*CommitGraph)?,
        pub map: IdMap(T),
        pub buf: std.ArrayList(u8),
        pub parent_buf: std.ArrayList(u8),

        /// Create a new `Graph` with `objects` finder and optional commit-graph `cache`.
        pub static fn new(objects: ObjectFinder, cache: (*CommitGraph)?): @This() {
            const Self = @This();
            return Self {
                find: objects,
                cache: cache,
                map: .{},
                buf: .empty,
                parent_buf: .empty,
            };
        }

        /// Free internal map and scratch buffers.
        pub fn deinit(*_, alloc: std.mem.Allocator) {
            _.map.deinit(alloc);
            _.buf.deinit(alloc);
            _.parent_buf.deinit(alloc);
        }

        /// Return the optional commit-graph accelerator.
        pub fn commitGraph(): (*CommitGraph)? {
            return _.cache;
        }

        /// Number of commits stored in this graph's map.
        pub fn len(): usize {
            return _.map.count();
        }

        /// Return `true` if no commits are stored.
        pub fn isEmpty(): bool {
            return _.map.count() == 0;
        }

        /// Return `true` if `id` is present in the graph map.
        pub fn contains(id: ObjectId): bool {
            return _.map.contains(id);
        }

        /// Return a copy of the data associated with `id`, if present.
        pub fn get(id: ObjectId): T? {
            return _.map.get(id);
        }

        /// Return a mutable pointer to the data associated with `id`, if present.
        pub fn getMut(*_, id: ObjectId): (*T)? {
            return _.map.getPtr(id);
        }

        /// Insert `id -> value`, returning the previous value if `id` was already present.
        pub fn insert(*_, alloc: std.mem.Allocator, id: ObjectId, value: T): !T? {
            const gop = try _.map.getOrPut(alloc, id);
            if (gop.found_existing) {
                const prev = gop.value_ptr.*;
                gop.value_ptr.* = value;
                return prev;
            }
            gop.value_ptr.* = value;
            return null;
        }

        /// Remove all stored entries while keeping capacity.
        pub fn clear(*_) {
            _.map.clearRetainingCapacity();
        }

        /// Detach and return the underlying `IdMap(T)`, resetting `_.map` to empty.
        pub fn detach(*_): IdMap(T) {
            const out = _.map;
            _.map = .{};
            return out;
        }

        /// Try to look up `id`, returning a `LazyCommit` if found and is a commit, or `null` otherwise.
        pub fn tryLookup(*_, alloc: std.mem.Allocator, id: Oid): TryLookupResult {
            return tryLookupRaw(id, _.find, _.cache, &_.buf, alloc);
        }

        /// Look up `id`, returning `RevwalkError.NotFound` if absent or not a commit.
        pub fn lookup(*_, alloc: std.mem.Allocator, id: Oid): LookupResult {
            switch (_.tryLookup(alloc, id)) {
                .ok => |maybe| {
                    if (c := maybe) return LookupResult { ok: c };
                    return LookupResult { err: RevwalkError.NotFound };
                },
                .err => |e| return LookupResult { err: e },
            }
        }

        /// Look up `id` without failing if absent; if found, ensure `id` is inserted with `default_val`
        /// and invoke `updateFn(ctx, ptr)` on the stored data.
        pub fn tryLookupOrInsertDefault(
            *_,
            alloc: std.mem.Allocator,
            id: ObjectId,
            default_val: T,
            ctx: *anyopaque,
            updateFn: fn (*anyopaque, *T): void,
        ): TryLookupResult {
            const res = tryLookupRaw(id.asOid(), _.find, _.cache, &_.buf, alloc);
            switch (res) {
                .ok => |maybe| {
                    if (c := maybe) {
                        const gop = _.map.getOrPut(alloc, id) catch return TryLookupResult { err: RevwalkError.OutOfMemory };
                        if (!gop.found_existing) {
                            gop.value_ptr.* = default_val;
                        }
                        updateFn(ctx, gop.value_ptr);
                        return TryLookupResult { ok: c };
                    }
                    return TryLookupResult { ok: null };
                },
                .err => |e| return TryLookupResult { err: e },
            }
        }

        /// Insert the parents of commit `id` into the graph, invoking `newParentData` for newly
        /// discovered parents and `updateExisting` for already-tracked parents.
        /// If `first_parent` is true, only the first parent is visited.
        pub fn insertParents(
            *_,
            alloc: std.mem.Allocator,
            id: Oid,
            ctx: *anyopaque,
            newParentData: fn (*anyopaque, ObjectId, SecondsSinceUnixEpoch): T,
            updateExisting: fn (*anyopaque, ObjectId, *T): void,
            first_parent: bool,
        ): RevwalkError {
            const commit = switch (_.lookup(alloc, id)) {
                .ok => |c| c,
                .err => |e| return e,
            };

            let parents: std.ArrayList(ObjectId) = .empty;
            defer parents.deinit(alloc);

            let pit = commit.iterParents();
            while (pres := pit.next()) {
                switch (pres) {
                    .ok => |pid| parents.append(alloc, pid) catch return RevwalkError.OutOfMemory,
                    .err => |e| return e,
                }
            }

            for (parent_id of parents.items) {
                const gop = _.map.getOrPut(alloc, parent_id) catch return RevwalkError.OutOfMemory;
                if (!gop.found_existing) {
                    const p_res = tryLookupRaw(parent_id.asOid(), _.find, _.cache, &_.parent_buf, alloc);
                    switch (p_res) {
                        .ok => |maybe_p| {
                            if (p := maybe_p) {
                                const ts: SecondsSinceUnixEpoch = switch (p.committerTimestamp()) {
                                    .ok => |t| t,
                                    .err => 0,
                                };
                                gop.value_ptr.* = newParentData(ctx, parent_id, ts);
                            } else {
                                // Skip missing objects (e.g. shallow clones)
                                * = _.map.remove(parent_id);
                            }
                        },
                        .err => |e| {
                            * = _.map.remove(parent_id);
                            return e;
                        },
                    }
                } else {
                    updateExisting(ctx, parent_id, gop.value_ptr);
                }
                if (first_parent) break;
            }
            return RevwalkError.None;
        }
    };
}
