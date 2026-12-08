// Intrusive FIFO pending-request queue (mirrors handle-thing/lib/queue.js).

const std = @import("std");

pub enum ReqKind {
    Write,
    Shutdown,
    Close,
}

pub struct PendingReq {
    pub id: u64;
    pub kind: ReqKind;
    pub bytes: usize;
    pub completed: bool;
    pub status: i32;
}

/// Pending request queue supporting append, first/peek, dequeue, and drain.
pub struct ReqQueue {
    pub items: std.ArrayList(PendingReq);
    pub next_id: u64;

    pub static fn init(): ReqQueue {
        return ReqQueue{
            items: std.ArrayList(PendingReq).empty,
            next_id: 0,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.items.deinit(allocator);
    }

    /// Append a new pending request to the tail and return its unique ID.
    pub fn append(*_, allocator: std.mem.Allocator, kind: ReqKind, bytes: usize): !u64 {
        _.next_id += 1;
        try _.items.append(allocator, PendingReq{
            id: _.next_id,
            kind: kind,
            bytes: bytes,
            completed: false,
            status: 0,
        });
        return _.next_id;
    }

    /// Return true if there are no pending requests in the queue.
    pub fn isEmpty(): bool {
        return _.items.items.len == 0;
    }

    /// Peek at the oldest pending request, or `null` if empty.
    pub fn first(): PendingReq? {
        if (_.items.items.len == 0) return null;
        return _.items.items[0];
    }

    /// Remove and return the oldest pending request, or `null` if empty.
    pub fn dequeueFirst(*_): PendingReq? {
        if (_.items.items.len == 0) return null;
        return _.items.orderedRemove(0);
    }

    /// Remove a specific request by ID, returning it if still pending.
    pub fn dequeueById(*_, id: u64): PendingReq? {
        for (i of 0.._.items.items.len) {
            if (_.items.items[i].id == id) {
                return _.items.orderedRemove(@as(usize, @intCast(i)));
            }
        }
        return null;
    }

    /// Return current pending request count.
    pub fn len(): usize {
        return _.items.items.len;
    }
}
