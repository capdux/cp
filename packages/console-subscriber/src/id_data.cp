// Generic ID-indexed entity table with dirty tracking and retention cleanup (src/aggregator/id_data.rs).

const std = @import("std");
import { ShrinkPolicy } from "./shrink.cp";

/// Entry state inside `IdDataTable`, tracking creation, dirty flag, and close timestamp.
pub struct IdDataEntry {
    id: u64 = 0,
    meta_id: u64 = 0,
    unsent_new: bool = true,
    dirty: bool = true,
    created_at_ns: u64 = 0,
    dropped_at_ns: u64? = null,
    tag: u32 = 0,

    pub static fn init(id: u64, meta_id: u64, created_at_ns: u64, tag: u32): IdDataEntry {
        return IdDataEntry{
            id: id,
            meta_id: meta_id,
            unsent_new: true,
            dirty: true,
            created_at_ns: created_at_ns,
            dropped_at_ns: null,
            tag: tag,
        };
    }

    pub fn isClosed(): bool {
        return _.dropped_at_ns != null;
    }

    pub fn markDirty(*_) {
        _.dirty = true;
    }

    pub fn markClosed(*_, at_ns: u64) {
        _.dropped_at_ns = at_ns;
        _.dirty = true;
    }

    pub fn takeUnsentNew(*_): bool {
        const was = _.unsent_new;
        _.unsent_new = false;
        return was;
    }

    pub fn takeDirty(*_): bool {
        const was = _.dirty;
        _.dirty = false;
        return was;
    }
}

/// Snapshot filter mode for querying `IdDataTable` (mirrors `aggregator::id_data::Include`).
pub enum IdDataInclude: u8 {
    UpdatedOnly,
    All,
}

/// Summary statistics for an `IdDataTable`.
pub struct IdDataSummary {
    total: usize = 0,
    active: usize = 0,
    closed: usize = 0,
    dirty: usize = 0,
    unsent_new: usize = 0,
}

/// Mirrors `aggregator::id_data::IdData<T>` in upstream `console-subscriber`.
/// Stores tracked entity metadata keyed by `u64` ID, supporting incremental
/// (`sinceLastUpdate`) and full (`all`) extraction, plus retention-based cleanup
/// (`dropClosed`) and periodic memory shrinking.
pub struct IdDataTable {
    entries: std.ArrayList(IdDataEntry) = std.ArrayList(IdDataEntry).empty,
    policy: ShrinkPolicy = ShrinkPolicy.init(),
    total_inserted: u64 = 0,
    total_purged: u64 = 0,

    pub static fn init(): IdDataTable {
        return IdDataTable{};
    }

    pub static fn withPolicy(policy: ShrinkPolicy): IdDataTable {
        return IdDataTable{ policy: policy };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.entries.deinit(alloc);
    }

    pub fn len(): usize {
        return _.entries.items.len;
    }

    pub fn isEmpty(): bool {
        return _.entries.items.len == 0;
    }

    /// Insert or replace an entity entry by ID.
    pub fn insert(*_, alloc: std.mem.Allocator, entry: IdDataEntry): !void {
        for (*e of _.entries.items) {
            if (e.id == entry.id) {
                e = entry;
                return;
            }
        }
        _.entries.append(alloc, entry)?;
        _.total_inserted += 1;
    }

    /// Look up a mutable reference to an entry by ID.
    pub fn get(*_, id: u64): (*IdDataEntry)? {
        for (i of 0.._.entries.items.len) {
            if (_.entries.items[i].id == id) return &_.entries.items[i];
        }
        return null;
    }

    /// Check whether an ID is currently present in the table.
    pub fn contains(id: u64): bool {
        for (e of _.entries.items) {
            if (e.id == id) return true;
        }
        return false;
    }

    /// Mark an entity as dirty so it is included in the next delta publish.
    pub fn markDirty(*_, id: u64): bool {
        if (e := _.get(id)) {
            e.markDirty();
            return true;
        }
        return false;
    }

    /// Mark an entity as closed at timestamp `at_ns`.
    pub fn markClosed(*_, id: u64, at_ns: u64): bool {
        if (e := _.get(id)) {
            e.markClosed(at_ns);
            return true;
        }
        return false;
    }

    /// Collect IDs of entries that are either newly created or dirty since the
    /// last publish, clearing their dirty flags.
    pub fn sinceLastUpdate(*_, alloc: std.mem.Allocator): ([]u64)! {
        let out: std.ArrayList(u64) = std.ArrayList(u64).empty;
        errdefer out.deinit(alloc);
        for (*e of _.entries.items) {
            if (e.unsent_new || e.dirty) {
                out.append(alloc, e.id)?;
                e.unsent_new = false;
                e.dirty = false;
            }
        }
        return out.toOwnedSlice(alloc);
    }

    /// Collect all IDs currently stored in the table without clearing dirty flags.
    pub fn allIds(alloc: std.mem.Allocator): ([]u64)! {
        let out: std.ArrayList(u64) = std.ArrayList(u64).empty;
        errdefer out.deinit(alloc);
        for (e of _.entries.items) {
            out.append(alloc, e.id)?;
        }
        return out.toOwnedSlice(alloc);
    }

    /// Collect IDs matching `include` (`All` or `UpdatedOnly`).
    pub fn collectIds(*_, alloc: std.mem.Allocator, include: IdDataInclude): ([]u64)! {
        return switch (include) {
            .All => _.allIds(alloc),
            .UpdatedOnly => _.sinceLastUpdate(alloc),
        };
    }

    /// Remove closed entries whose `dropped_at_ns + retention_ns <= now_ns`
    /// and optionally shrink backing storage. Returns number of removed entries.
    pub fn dropClosed(*_, alloc: std.mem.Allocator, now_ns: u64, retention_ns: u64): usize {
        let write_idx: usize = 0;
        let removed: usize = 0;
        for (i of 0.._.entries.items.len) {
            const e = _.entries.items[i];
            if (da := e.dropped_at_ns) {
                if (now_ns >= da + retention_ns) {
                    removed += 1;
                    continue;
                }
            }
            _.entries.items[write_idx] = e;
            write_idx += 1;
        }
        _.entries.items.len = write_idx;
        _.total_purged += removed;
        if (_.policy.shouldShrink(now_ns, _.entries.items.len, _.entries.capacity, @sizeOf(IdDataEntry))) {
            _.entries.shrinkAndFree(alloc, _.entries.items.len);
            _.policy.recordShrink(now_ns);
        }
        return removed;
    }

    /// Compute live summary metrics for observability and diagnostics.
    pub fn summarize(): IdDataSummary {
        let s = IdDataSummary{ total: _.entries.items.len };
        for (e of _.entries.items) {
            if (e.dropped_at_ns != null) {
                s.closed += 1;
            } else {
                s.active += 1;
            }
            if (e.dirty) s.dirty += 1;
            if (e.unsent_new) s.unsent_new += 1;
        }
        return s;
    }
}
