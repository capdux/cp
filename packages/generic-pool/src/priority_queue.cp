// Queue and PriorityQueue for waiting resource requests
// Ported from lib/Queue.js and lib/PriorityQueue.js
const std = @import("std");
import { ManagedVec } from "cap:col";

import { Deque } from "./deque.cp";

/// FIFO Queue backed by `Deque<T>` (mirrors lib/Queue.js).
pub struct Queue<T> {
    deque: Deque<T>,

    pub static fn init(allocator: std.mem.Allocator): Queue<T> {
        return Queue<T>{
            deque: Deque<T>.init(allocator),
        };
    }

    pub fn deinit(*_) {
        _.deque.deinit();
    }

    pub fn len(): usize {
        return _.deque.len();
    }

    pub fn isEmpty(): bool {
        return _.deque.isEmpty();
    }

    pub fn push(*_, item: T): !void {
        _.deque.push(item)?;
    }

    pub fn shift(*_): T? {
        return _.deque.shift();
    }

    pub fn head(): T? {
        return _.deque.head();
    }

    pub fn tail(): T? {
        return _.deque.tail();
    }

    pub fn clear(*_) {
        _.deque.clear();
    }
}

/// Multi-bucket priority queue where priority 0 is highest and `size - 1` is lowest.
/// Mirrors upstream `PriorityQueue(size)` from lib/PriorityQueue.js.
pub struct PriorityQueue<T> {
    allocator: std.mem.Allocator,
    slots: std.ArrayList(Queue<T>),
    slot_count: usize,

    pub static fn init(allocator: std.mem.Allocator, size: usize): !PriorityQueue<T> {
        const clamped = if (size < 1) 1 else size;
        let slots = ManagedVec<Queue<T>>.init(allocator);
        errdefer {
            for (i of 0..slots.items.len) {
                slots.items[i].deinit();
            }
            slots.deinit();
        }
        for (i of 0..clamped) {
            * = i;
            slots.push(Queue<T>.init(allocator))?;
        }
        return PriorityQueue<T>{
            allocator: allocator,
            slots: slots,
            slot_count: clamped,
        };
    }

    pub fn deinit(*_) {
        for (i of 0.._.slots.items.len) {
            _.slots.items[i].deinit();
        }
        _.slots.deinit(_.allocator);
        _.slot_count = 0;
    }

    /// Total number of queued elements across all priority buckets.
    pub fn len(): usize {
        let total: usize = 0;
        for (i of 0.._.slots.items.len) {
            total += _.slots.items[i].len();
        }
        return total;
    }

    pub fn isEmpty(): bool {
        return _.len() == 0;
    }

    pub fn priorityRange(): usize {
        return _.slot_count;
    }

    /// Enqueues `item` into the bucket for `priority` (clamped to `slot_count - 1` if out of range).
    pub fn enqueue(*_, item: T, priority: usize): !void {
        let idx = priority;
        if (idx >= _.slot_count) {
            idx = _.slot_count - 1;
        }
        _.slots.items[idx].push(item)?;
    }

    /// Dequeues the highest-priority (lowest index) element, FIFO within the same priority.
    pub fn dequeue(*_): T? {
        for (i of 0.._.slots.items.len) {
            if (_.slots.items[i].len() > 0) {
                return _.slots.items[i].shift();
            }
        }
        return null;
    }

    /// Peeks the next element that would be dequeued without removing it.
    pub fn head(): T? {
        for (i of 0.._.slots.items.len) {
            if (_.slots.items[i].len() > 0) {
                return _.slots.items[i].head();
            }
        }
        return null;
    }

    /// Peeks the lowest-priority, most recently added element.
    pub fn tail(): T? {
        let i = _.slots.items.len;
        while (i > 0) {
            i -= 1;
            if (_.slots.items[i].len() > 0) {
                return _.slots.items[i].tail();
            }
        }
        return null;
    }

    /// Removes all elements from every priority bucket.
    pub fn clear(*_) {
        for (i of 0.._.slots.items.len) {
            _.slots.items[i].clear();
        }
    }
}
