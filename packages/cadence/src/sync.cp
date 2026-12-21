// Thread-safe FIFO metric queue (`cadence::sync`) used by `QueuingMetricSink`
// and `SpyMetricSink`. Supports optional bounded capacity and clean close semantics.

const std = @import("std");
import { CadenceError } from "./types.cp";

struct SpinMutex {
    locked: std.atomic.Value(bool) = std.atomic.Value(bool).init(false),
    pub fn lock(*_) {
        while (_.locked.swap(true, .acquire)) { std.atomic.spinLoopHint(); }
    }
    pub fn unlock(*_) {
        _.locked.store(false, .release);
    }
}

/// Thread-safe FIFO queue of owned `[]u8` metric byte slices.
pub struct SyncQueue {
    allocator: std.mem.Allocator,
    mutex: SpinMutex,
    buf: [][]u8,
    head: usize,
    len: usize,
    max_capacity: usize?,
    closed: bool,
    dropped_count: u64,
    enqueued_count: u64,
    dequeued_count: u64,

    /// Creates a new queue. Pass `max_capacity = null` for unbounded growth,
    /// or `max_capacity = N` to reject pushes with `CadenceError.QueueFull` when full.
    pub static fn init(alloc: std.mem.Allocator, max_capacity: usize?): !SyncQueue {
        let initial_cap: usize = 16;
        if (mc := max_capacity) {
            if (mc < 16) initial_cap = mc;
        }
        const buf = if (initial_cap > 0) try unsafe { alloc.alloc([]u8, initial_cap) } else try unsafe { alloc.alloc([]u8, 0) };
        return SyncQueue{
            .allocator = alloc,
            .mutex = SpinMutex{},
            .buf = buf,
            .head = 0,
            .len = 0,
            .max_capacity = max_capacity,
            .closed = false,
            .dropped_count = 0,
            .enqueued_count = 0,
            .dequeued_count = 0,
        };
    }

    fn growLocked(*_): !void {
        let new_cap: usize = if (_.buf.len == 0) 8 else _.buf.len * 2;
        if (mc := _.max_capacity) {
            if (new_cap > mc) new_cap = mc;
        }
        let new_buf = try unsafe { _.allocator.alloc([]u8, new_cap) };
        for (i of 0.._.len) {
            new_buf[i] = _.buf[(_.head + i) % _.buf.len];
        }
        if (_.buf.len > 0) {
            unsafe { _.allocator.free(_.buf); }
        }
        _.buf = new_buf;
        _.head = 0;
    }

    /// Copies `payload` and pushes it onto the back of the queue.
    /// Returns `QueueFull` if bounded capacity is reached, or `Disconnected` if closed.
    pub fn pushCopy(*_, payload: []const u8): CadenceError!void {
        _.mutex.lock();
        defer _.mutex.unlock();

        if (_.closed) {
            return CadenceError.Disconnected;
        }
        if (mc := _.max_capacity) {
            if (_.len >= mc) {
                _.dropped_count += 1;
                return CadenceError.QueueFull;
            }
        }
        if (_.len == _.buf.len) {
            _.growLocked() catch return CadenceError.OutOfMemory;
        }
        const copy = unsafe { _.allocator.dupe(u8, payload) } catch return CadenceError.OutOfMemory;
        const tail = (_.head + _.len) % _.buf.len;
        _.buf[tail] = copy;
        _.len += 1;
        _.enqueued_count += 1;
    }

    /// Pops the oldest owned payload from the front of the queue, or returns `null` if empty.
    /// Caller owns the returned slice and must free it with `queue.allocator.free(item)`.
    pub fn tryPop(*_): ([]u8)? {
        _.mutex.lock();
        defer _.mutex.unlock();

        if (_.len == 0) return null;
        const item = _.buf[_.head];
        _.head = (_.head + 1) % _.buf.len;
        _.len -= 1;
        _.dequeued_count += 1;
        return item;
    }

    /// Returns the number of items currently queued.
    pub fn count(*_): usize {
        _.mutex.lock();
        defer _.mutex.unlock();
        return _.len;
    }

    /// Returns true if the queue has no buffered items.
    pub fn isEmpty(*_): bool {
        return _.count() == 0;
    }

    /// Returns true if bounded and currently at maximum capacity.
    pub fn isFull(*_): bool {
        _.mutex.lock();
        defer _.mutex.unlock();
        if (mc := _.max_capacity) {
            return _.len >= mc;
        }
        return false;
    }

    /// Returns configured maximum capacity, or `null` if unbounded.
    pub fn maxCapacity(): usize? {
        return _.max_capacity;
    }

    /// Returns cumulative count of dropped pushes due to full bounded queue.
    pub fn droppedCount(*_): u64 {
        _.mutex.lock();
        defer _.mutex.unlock();
        return _.dropped_count;
    }

    /// Returns cumulative count of successfully enqueued items.
    pub fn enqueuedCount(*_): u64 {
        _.mutex.lock();
        defer _.mutex.unlock();
        return _.enqueued_count;
    }

    /// Marks the queue closed so subsequent pushes fail with `Disconnected`.
    pub fn close(*_) {
        _.mutex.lock();
        defer _.mutex.unlock();
        _.closed = true;
    }

    /// Returns true if the queue has been closed.
    pub fn isClosed(*_): bool {
        _.mutex.lock();
        defer _.mutex.unlock();
        return _.closed;
    }

    /// Frees all remaining queued payloads and the backing ring buffer.
    pub fn deinit(*_) {
        _.mutex.lock();
        defer _.mutex.unlock();
        for (i of 0.._.len) {
            const idx = (_.head + i) % _.buf.len;
            unsafe { _.allocator.free(_.buf[idx]); }
        }
        _.len = 0;
        _.head = 0;
        if (_.buf.len > 0) {
            unsafe { _.allocator.free(_.buf); }
        }
    }
}
