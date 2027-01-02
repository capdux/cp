// Advanced Batch Scheduler: Priority Queue, Request Deduplication, Dead-Letter Queue,
// and Latency Percentile Statistics (p50/p90/p95/p99)
// (Extends ai@7.1.1 src/batch/*).

import { strEq } from "cap:ascii";
import { BatchRequestItem, BatchResultItem } from "./batch.cp";
import { fnv1aHash64, currentTimeMs } from "./util.cp";
const std = @import("std");
import { ManagedVec } from "cap:col";

pub enum BatchPriority {
    Low,
    Normal,
    High,
    Urgent,
}

pub fn priorityRank(p: BatchPriority): u8 {
    switch (p) {
        .Low => return 1,
        .Normal => return 2,
        .High => return 3,
        .Urgent => return 4,
    }
}

pub struct ScheduledBatchItem {
    request: BatchRequestItem,
    priority: BatchPriority = .Normal,
    enqueued_at_ms: i64 = 0,
    attempts: usize = 0,
    max_attempts: usize = 3,
    content_hash: u64 = 0,
}

pub struct BatchPriorityQueue {
    items: ManagedVec<ScheduledBatchItem> = ManagedVec<ScheduledBatchItem>.init(std.heap.page_allocator),
    seen_hashes: ManagedVec<u64> = ManagedVec<u64>.init(std.heap.page_allocator),
    deduplicate: bool = true,
    dedup_skipped: usize = 0,

    pub static fn init(deduplicate: bool): BatchPriorityQueue {
        return BatchPriorityQueue{ deduplicate: deduplicate };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.items.deinit();
        _.seen_hashes.deinit();
    }

    pub fn enqueue(
        *_,
        allocator: std.mem.Allocator,
        req: BatchRequestItem,
        priority: BatchPriority,
        max_attempts: usize
    ): !bool {
        let h = hashBatchRequest(req);
        if (_.deduplicate) {
            for (sh of _.seen_hashes.items) {
                if (sh == h) {
                    _.dedup_skipped += 1;
                    return false;
                }
            }
            if (_.seen_hashes.buf.len == 0) _.seen_hashes.alloc = allocator;
            try _.seen_hashes.push(h);
        }
        let entry = ScheduledBatchItem{
            request: req,
            priority: priority,
            enqueued_at_ms: currentTimeMs(),
            attempts: 0,
            max_attempts: if (max_attempts == 0) 3 else max_attempts,
            content_hash: h,
        };
        // Insert maintaining descending priority order (FIFO within same priority)
        let insert_idx = _.items.items.len;
        let i: usize = 0;
        while (i < _.items.items.len) {
            if (priorityRank(priority) > priorityRank(_.items.items[i].priority)) {
                insert_idx = i;
                break;
            }
            i += 1;
        }
        if (_.items.buf.len == 0) _.items.alloc = allocator;
        try _.items.insert(insert_idx, entry);
        return true;
    }

    pub fn dequeue(*_): ScheduledBatchItem? {
        if (_.items.items.len == 0) return null;
        return _.items.orderedRemove(0);
    }

    pub fn len(): usize {
        return _.items.items.len;
    }

    pub fn isEmpty(): bool {
        return _.items.items.len == 0;
    }
}

pub fn hashBatchRequest(req: BatchRequestItem): u64 {
    let h = fnv1aHash64(req.system orelse "");
    h ^= fnv1aHash64(req.prompt orelse "");
    h *%= 1099511628211;
    for (m of req.messages) {
        h ^= fnv1aHash64(m.content_text);
        h *%= 1099511628211;
    }
    return h;
}

// ============================================================================
// Dead-Letter Queue (Failed Batch Items with Retry Eligibility)
// ============================================================================

pub struct DeadLetterEntry {
    request: BatchRequestItem,
    last_error: string = "",
    attempts: usize = 0,
    failed_at_ms: i64 = 0,
}

pub struct DeadLetterQueue {
    entries: ManagedVec<DeadLetterEntry> = ManagedVec<DeadLetterEntry>.init(std.heap.page_allocator),

    pub static fn init(): DeadLetterQueue {
        return DeadLetterQueue{};
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.entries.deinit();
    }

    pub fn push(*_, allocator: std.mem.Allocator, req: BatchRequestItem, err_msg: string, attempts: usize)! {
        if (_.entries.buf.len == 0) _.entries.alloc = allocator;
        try _.entries.push(DeadLetterEntry{
            request: req,
            last_error: err_msg,
            attempts: attempts,
            failed_at_ms: currentTimeMs(),
        });
    }

    pub fn len(): usize {
        return _.entries.items.len;
    }

    pub fn clear(*_) {
        _.entries.clearRetainingCapacity();
    }
}

// ============================================================================
// Latency Percentile Statistics (min / max / mean / p50 / p90 / p95 / p99)
// ============================================================================

pub struct LatencyPercentiles {
    count: usize = 0,
    min_ms: i64 = 0,
    max_ms: i64 = 0,
    mean_ms: f64 = 0.0,
    p50_ms: i64 = 0,
    p90_ms: i64 = 0,
    p95_ms: i64 = 0,
    p99_ms: i64 = 0,
}

pub fn computeLatencyPercentiles(
    allocator: std.mem.Allocator,
    results: []const BatchResultItem
): !LatencyPercentiles {
    if (results.len == 0) return LatencyPercentiles{};
    let sorted = try unsafe { allocator.alloc(i64, results.len) };
    defer { unsafe { allocator.free(sorted); } }
    let sum: i64 = 0;
    let i: usize = 0;
    while (i < results.len) {
        sorted[i] = results[i].latency_ms;
        sum += results[i].latency_ms;
        i += 1;
    }
    // Insertion sort ascending
    let a: usize = 1;
    while (a < sorted.len) {
        let key = sorted[a];
        let b = a;
        while (b > 0 && sorted[b - 1] > key) {
            sorted[b] = sorted[b - 1];
            b -= 1;
        }
        sorted[b] = key;
        a += 1;
    }

    return LatencyPercentiles{
        count: sorted.len,
        min_ms: sorted[0],
        max_ms: sorted[sorted.len - 1],
        mean_ms: @as(f64, @floatFromInt(sum)) / @as(f64, @floatFromInt(sorted.len)),
        p50_ms: percentileAt(sorted, 0.50),
        p90_ms: percentileAt(sorted, 0.90),
        p95_ms: percentileAt(sorted, 0.95),
        p99_ms: percentileAt(sorted, 0.99),
    };
}

fn percentileAt(sorted: []const i64, p: f64): i64 {
    if (sorted.len == 0) return 0;
    let idx_f = p * @as(f64, @floatFromInt(sorted.len - 1));
    let idx: usize = @intFromFloat(idx_f + 0.5);
    if (idx >= sorted.len) return sorted[sorted.len - 1];
    return sorted[idx];
}
