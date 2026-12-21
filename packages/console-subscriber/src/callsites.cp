// Fixed-inline + overflow callsite ID set for console-subscriber (src/callsites.rs).

const std = @import("std");

pub const INLINE_CALLSITE_CAPACITY: usize = 32;

/// Fast set of tracing callsite metadata IDs.
/// Keeps up to `INLINE_CALLSITE_CAPACITY` IDs inline in a fixed array for
/// cache-friendly lookup on the hot tracing path, spilling to a heap list
/// only if more callsites are registered.
pub struct Callsites {
    inline_ids: [INLINE_CALLSITE_CAPACITY]u64 = std.mem.zeroes([INLINE_CALLSITE_CAPACITY]u64),
    inline_len: usize = 0,
    spill: std.ArrayList(u64) = std.ArrayList(u64).empty,
    has_spilled: bool = false,

    pub static fn init(): Callsites {
        return Callsites{};
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.spill.deinit(alloc);
        _.inline_len = 0;
        _.has_spilled = false;
    }

    /// Insert a callsite metadata ID into the set. Duplicate IDs are ignored.
    /// Returns `true` if the ID was newly inserted, `false` if already present.
    pub fn insert(*_, alloc: std.mem.Allocator, meta_id: u64): bool! {
        if (meta_id == 0) return false;
        if (_.contains(meta_id)) return false;

        if (_.inline_len < INLINE_CALLSITE_CAPACITY) {
            _.inline_ids[_.inline_len] = meta_id;
            _.inline_len += 1;
            return true;
        }

        _.has_spilled = true;
        _.spill.append(alloc, meta_id)?;
        return true;
    }

    /// Check whether `meta_id` is registered in this callsite set.
    pub fn contains(meta_id: u64): bool {
        if (meta_id == 0) return false;
        for (i of 0.._.inline_len) {
            if (_.inline_ids[i] == meta_id) return true;
        }
        if (_.has_spilled) {
            for (id of _.spill.items) {
                if (id == meta_id) return true;
            }
        }
        return false;
    }

    /// Remove a callsite ID if present. Returns `true` if removed.
    pub fn remove(*_, meta_id: u64): bool {
        for (i of 0.._.inline_len) {
            if (_.inline_ids[i] == meta_id) {
                _.inline_ids[i] = _.inline_ids[_.inline_len - 1];
                _.inline_ids[_.inline_len - 1] = 0;
                _.inline_len -= 1;
                return true;
            }
        }
        if (_.has_spilled) {
            for (i of 0.._.spill.items.len) {
                if (_.spill.items[i] == meta_id) {
                    * = _.spill.swapRemove(i);
                    return true;
                }
            }
        }
        return false;
    }

    /// Total number of registered callsite IDs (inline + spilled).
    pub fn len(): usize {
        return _.inline_len + _.spill.items.len;
    }

    pub fn isEmpty(): bool {
        return _.len() == 0;
    }

    pub fn didSpill(): bool {
        return _.has_spilled;
    }

    /// Clear all inline and spilled callsites.
    pub fn clear(*_) {
        for (i of 0.._.inline_len) {
            _.inline_ids[i] = 0;
        }
        _.inline_len = 0;
        _.spill.clearRetainingCapacity();
        _.has_spilled = false;
    }

    /// Export all registered callsite IDs into a newly allocated slice.
    pub fn toSlice(alloc: std.mem.Allocator): ([]u64)! {
        const total = _.len();
        let out = unsafe { alloc.alloc(u64, total) }?;
        for (i of 0.._.inline_len) {
            out[i] = _.inline_ids[i];
        }
        for (i of 0.._.spill.items.len) {
            out[_.inline_len + i] = _.spill.items[i];
        }
        return out;
    }
}

/// Categorized registry of all Tokio instrumentation callsite kinds tracked
/// by `ConsoleLayer`.
pub struct CallsiteRegistry {
    spawn_callsites: Callsites = Callsites.init(),
    waker_callsites: Callsites = Callsites.init(),
    resource_callsites: Callsites = Callsites.init(),
    async_op_callsites: Callsites = Callsites.init(),
    async_op_poll_callsites: Callsites = Callsites.init(),
    poll_op_callsites: Callsites = Callsites.init(),
    resource_state_update_callsites: Callsites = Callsites.init(),
    async_op_state_update_callsites: Callsites = Callsites.init(),

    pub static fn init(): CallsiteRegistry {
        return CallsiteRegistry{};
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.spawn_callsites.deinit(alloc);
        _.waker_callsites.deinit(alloc);
        _.resource_callsites.deinit(alloc);
        _.async_op_callsites.deinit(alloc);
        _.async_op_poll_callsites.deinit(alloc);
        _.poll_op_callsites.deinit(alloc);
        _.resource_state_update_callsites.deinit(alloc);
        _.async_op_state_update_callsites.deinit(alloc);
    }

    pub fn totalRegistered(): usize {
        return _.spawn_callsites.len() +
            _.waker_callsites.len() +
            _.resource_callsites.len() +
            _.async_op_callsites.len() +
            _.async_op_poll_callsites.len() +
            _.poll_op_callsites.len() +
            _.resource_state_update_callsites.len() +
            _.async_op_state_update_callsites.len();
    }
}
