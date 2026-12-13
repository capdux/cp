// Thread-local span stack tracking for console-subscriber (src/stack.rs).

const std = @import("std");

/// Entry on a thread's active span stack, recording whether the span was
/// entered (and thus owns a logical context) or merely pushed as a duplicate.
pub struct ContextId {
    id: u64 = 0,
    duplicate: bool = false,

    pub static fn init(id: u64, duplicate: bool): ContextId {
        return ContextId{ id: id, duplicate: duplicate };
    }

    pub fn getId(): u64 {
        return _.id;
    }

    pub fn isDuplicate(): bool {
        return _.duplicate;
    }

    pub fn eql(other: ContextId): bool {
        return _.id == other.id && _.duplicate == other.duplicate;
    }
}

/// Per-thread stack of currently entered spans, used by ConsoleLayer to
/// determine the current task, resource, or async-op parent context.
pub struct SpanStack {
    entries: std.ArrayList(ContextId) = std.ArrayList(ContextId).empty,

    pub static fn init(): SpanStack {
        return SpanStack{};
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

    /// Push a span ID onto the stack. Returns `true` if the span was already
    /// present on the stack (marked as duplicate), or `false` if this is a
    /// fresh entry.
    pub fn push(*_, alloc: std.mem.Allocator, id: u64): bool! {
        const duplicate = _.contains(id);
        _.entries.append(alloc, ContextId{ id: id, duplicate: duplicate })?;
        return !duplicate;
    }

    /// Pop the matching span ID from the stack. Returns `true` if a non-duplicate
    /// entry was popped (meaning the span is truly exited on this thread).
    pub fn pop(*_, expected_id: u64): bool {
        if (_.entries.items.len == 0) return false;
        let idx = _.entries.items.len;
        while (idx > 0) {
            idx -= 1;
            if (_.entries.items[idx].id == expected_id) {
                const removed = _.entries.orderedRemove(idx);
                return !removed.duplicate;
            }
        }
        return false;
    }

    /// Return the topmost (most recently entered) span ID, if any.
    pub fn current(): u64? {
        if (_.entries.items.len == 0) return null;
        return _.entries.items[_.entries.items.len - 1].id;
    }

    /// Check whether a span ID is currently active anywhere on the stack.
    pub fn contains(id: u64): bool {
        for (entry of _.entries.items) {
            if (entry.id == id) return true;
        }
        return false;
    }

    /// Collect all active span IDs from outermost to innermost (excluding duplicates).
    pub fn collectUniqueIds(alloc: std.mem.Allocator): ([]u64)! {
        let out: std.ArrayList(u64) = std.ArrayList(u64).empty;
        errdefer out.deinit(alloc);
        for (entry of _.entries.items) {
            if (!entry.duplicate) {
                out.append(alloc, entry.id)?;
            }
        }
        return out.toOwnedSlice(alloc);
    }

    /// Return the underlying slice of ContextId entries.
    pub fn items(): []const ContextId {
        return _.entries.items;
    }

    /// Clear all entries from the stack.
    pub fn clear(*_) {
        _.entries.clearRetainingCapacity();
    }

    /// Return the depth of non-duplicate spans on the stack.
    pub fn uniqueDepth(): usize {
        let count: usize = 0;
        for (entry of _.entries.items) {
            if (!entry.duplicate) count += 1;
        }
        return count;
    }

    /// Find the nearest (innermost) span ID matching a predicate callback.
    pub fn findInnermost(pred: *const fn (u64) bool): u64? {
        let idx = _.entries.items.len;
        while (idx > 0) {
            idx -= 1;
            const sid = _.entries.items[idx].id;
            if (pred(sid)) return sid;
        }
        return null;
    }

    /// Find the outermost span ID matching a predicate callback.
    pub fn findOutermost(pred: *const fn (u64) bool): u64? {
        for (entry of _.entries.items) {
            if (pred(entry.id)) return entry.id;
        }
        return null;
    }

    /// Clone the stack into a newly allocated SpanStack.
    pub fn clone(alloc: std.mem.Allocator): SpanStack! {
        let out = SpanStack.init();
        errdefer out.deinit(alloc);
        out.entries.appendSlice(alloc, _.entries.items)?;
        return out;
    }
}
