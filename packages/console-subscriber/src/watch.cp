// Bounded event ring buffer and multi-client watch subscription manager (src/lib.rs & aggregator/mod.rs).

const std = @import("std");
import { Update, TaskDetails, State, Temporality } from "../../console-api/src/index.cp";
import { FlushSignal } from "./sync.cp";

/// Category of an event buffered between `ConsoleLayer` and `Aggregator`.
pub enum BufferedEventKind: u8 {
    Metadata,
    Spawn,
    Resource,
    AsyncOp,
    PollOp,
    Enter,
    Exit,
    Close,
    Wake,
    StateUpdate,
}

/// Compact queued event stored inside `EventRingBuffer`.
pub struct BufferedEvent {
    kind: BufferedEventKind = .Spawn,
    entity_id: u64 = 0,
    meta_id: u64 = 0,
    at_ns: u64 = 0,
    aux_u64: u64 = 0,
    aux_bool: bool = false,
}

/// Bounded ring buffer matching `console-subscriber`'s `DEFAULT_EVENT_BUFFER_CAPACITY`
/// channel with high-watermark flush signaling and per-category drop counters.
pub struct EventRingBuffer {
    slots: []BufferedEvent = [],
    head: usize = 0,
    tail: usize = 0,
    count: usize = 0,
    capacity: usize = 0,
    high_watermark: usize = 0,
    dropped_tasks: u64 = 0,
    dropped_resources: u64 = 0,
    dropped_async_ops: u64 = 0,
    dropped_other: u64 = 0,
    flush_signal: FlushSignal = FlushSignal.init(),

    pub static fn init(alloc: std.mem.Allocator, capacity: usize): EventRingBuffer! {
        const cap = if (capacity == 0) 16 else capacity;
        const slots = unsafe { alloc.alloc(BufferedEvent, cap) }?;
        return EventRingBuffer{
            slots: slots,
            capacity: cap,
            high_watermark: (cap * 3) / 4,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.slots.len > 0) {
            unsafe { alloc.free(_.slots); }
            _.slots = [];
        }
        _.head = 0;
        _.tail = 0;
        _.count = 0;
        _.capacity = 0;
    }

    pub fn len(): usize { return _.count; }
    pub fn isEmpty(): bool { return _.count == 0; }
    pub fn isFull(): bool { return _.count >= _.capacity; }
    pub fn totalDropped(): u64 {
        return _.dropped_tasks + _.dropped_resources + _.dropped_async_ops + _.dropped_other;
    }

    /// Push an event into the ring buffer. Returns `false` if full (incrementing
    /// the appropriate dropped-event counter and triggering a flush).
    pub fn push(*_, ev: BufferedEvent): bool {
        if (_.count >= _.capacity) {
            switch (ev.kind) {
                .Spawn, .Wake => { _.dropped_tasks += 1; },
                .Resource, .PollOp => { _.dropped_resources += 1; },
                .AsyncOp => { _.dropped_async_ops += 1; },
                else => { _.dropped_other += 1; },
            }
            _.flush_signal.trigger();
            return false;
        }
        _.slots[_.tail] = ev;
        _.tail = (_.tail + 1) % _.capacity;
        _.count += 1;
        if (_.count >= _.high_watermark) {
            _.flush_signal.trigger();
        }
        return true;
    }

    /// Pop the oldest event from the ring buffer, or `null` if empty.
    pub fn pop(*_): BufferedEvent? {
        if (_.count == 0) return null;
        const ev = _.slots[_.head];
        _.head = (_.head + 1) % _.capacity;
        _.count -= 1;
        return ev;
    }

    /// Drain up to `max_batch` events into `out_buf` and return the count drained.
    pub fn drainBatch(*_, out_buf: []BufferedEvent): usize {
        let n: usize = 0;
        while (n < out_buf.len && _.count > 0) {
            if (ev := _.pop()) {
                out_buf[n] = ev;
                n += 1;
            } else {
                break;
            }
        }
        return n;
    }
}

/// Active client subscription to `WatchUpdates` stream.
pub struct UpdateSubscription {
    id: u64 = 0,
    capacity: usize = 64,
    delivered_updates: u64 = 0,
    dropped_updates: u64 = 0,
    closed: bool = false,
    needs_initial_snapshot: bool = true,

    pub static fn init(id: u64, capacity: usize): UpdateSubscription {
        return UpdateSubscription{
            id: id,
            capacity: if (capacity == 0) 1 else capacity,
        };
    }

    pub fn markDelivered(*_) {
        _.delivered_updates += 1;
        _.needs_initial_snapshot = false;
    }

    pub fn close(*_) {
        _.closed = true;
    }
}

/// Active client subscription to `WatchTaskDetails` for a single task ID.
pub struct TaskDetailsSubscription {
    id: u64 = 0,
    task_id: u64 = 0,
    delivered: u64 = 0,
    closed: bool = false,

    pub static fn init(id: u64, task_id: u64): TaskDetailsSubscription {
        return TaskDetailsSubscription{ id: id, task_id: task_id };
    }

    pub fn close(*_) {
        _.closed = true;
    }
}

/// Active client subscription to `WatchState` temporality stream.
pub struct StateSubscription {
    id: u64 = 0,
    last_temporality: Temporality = .Live,
    delivered: u64 = 0,
    closed: bool = false,

    pub static fn init(id: u64, initial: Temporality): StateSubscription {
        return StateSubscription{ id: id, last_temporality: initial };
    }

    pub fn notify(*_, current: Temporality): bool {
        if (_.closed) return false;
        if (_.delivered == 0 || _.last_temporality != current) {
            _.last_temporality = current;
            _.delivered += 1;
            return true;
        }
        return false;
    }

    pub fn close(*_) {
        _.closed = true;
    }
}

/// Manages all connected gRPC console clients (update watchers, task-detail
/// watchers, and state watchers) with automatic closed-subscriber pruning.
pub struct WatchRegistry {
    next_sub_id: u64 = 1,
    update_subs: std.ArrayList(UpdateSubscription) = std.ArrayList(UpdateSubscription).empty,
    detail_subs: std.ArrayList(TaskDetailsSubscription) = std.ArrayList(TaskDetailsSubscription).empty,
    state_subs: std.ArrayList(StateSubscription) = std.ArrayList(StateSubscription).empty,

    pub static fn init(): WatchRegistry {
        return WatchRegistry{};
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.update_subs.deinit(alloc);
        _.detail_subs.deinit(alloc);
        _.state_subs.deinit(alloc);
    }

    pub fn subscribeUpdates(*_, alloc: std.mem.Allocator, capacity: usize): u64! {
        const sid = _.next_sub_id;
        _.next_sub_id += 1;
        _.update_subs.append(alloc, UpdateSubscription.init(sid, capacity))?;
        return sid;
    }

    pub fn subscribeTaskDetails(*_, alloc: std.mem.Allocator, task_id: u64): u64! {
        const sid = _.next_sub_id;
        _.next_sub_id += 1;
        _.detail_subs.append(alloc, TaskDetailsSubscription.init(sid, task_id))?;
        return sid;
    }

    pub fn subscribeState(*_, alloc: std.mem.Allocator, initial: Temporality): u64! {
        const sid = _.next_sub_id;
        _.next_sub_id += 1;
        _.state_subs.append(alloc, StateSubscription.init(sid, initial))?;
        return sid;
    }

    pub fn unsubscribe(*_, sub_id: u64): bool {
        for (*s of _.update_subs.items) {
            if (s.id == sub_id) { s.close(); return true; }
        }
        for (*s of _.detail_subs.items) {
            if (s.id == sub_id) { s.close(); return true; }
        }
        for (*s of _.state_subs.items) {
            if (s.id == sub_id) { s.close(); return true; }
        }
        return false;
    }

    /// Broadcast a state transition (Live <-> Paused) to all active state watchers.
    /// Returns the number of subscribers notified.
    pub fn broadcastState(*_, current: Temporality): usize {
        let notified: usize = 0;
        for (*s of _.state_subs.items) {
            if (s.notify(current)) notified += 1;
        }
        return notified;
    }

    /// Record an update publish across all open update watchers.
    pub fn recordUpdatePublish(*_): usize {
        let delivered: usize = 0;
        for (*s of _.update_subs.items) {
            if (!s.closed) {
                s.markDelivered();
                delivered += 1;
            }
        }
        return delivered;
    }

    /// Remove closed subscriptions from all three watcher tables.
    pub fn pruneClosed(*_): usize {
        let pruned: usize = 0;

        let u_write: usize = 0;
        for (i of 0.._.update_subs.items.len) {
            if (!_.update_subs.items[i].closed) {
                _.update_subs.items[u_write] = _.update_subs.items[i];
                u_write += 1;
            } else {
                pruned += 1;
            }
        }
        _.update_subs.items.len = u_write;

        let d_write: usize = 0;
        for (i of 0.._.detail_subs.items.len) {
            if (!_.detail_subs.items[i].closed) {
                _.detail_subs.items[d_write] = _.detail_subs.items[i];
                d_write += 1;
            } else {
                pruned += 1;
            }
        }
        _.detail_subs.items.len = d_write;

        let s_write: usize = 0;
        for (i of 0.._.state_subs.items.len) {
            if (!_.state_subs.items[i].closed) {
                _.state_subs.items[s_write] = _.state_subs.items[i];
                s_write += 1;
            } else {
                pruned += 1;
            }
        }
        _.state_subs.items.len = s_write;

        return pruned;
    }

    pub fn activeWatcherCount(): usize {
        let count: usize = 0;
        for (s of _.update_subs.items) if (!s.closed) count += 1;
        for (s of _.detail_subs.items) if (!s.closed) count += 1;
        for (s of _.state_subs.items) if (!s.closed) count += 1;
        return count;
    }
}
