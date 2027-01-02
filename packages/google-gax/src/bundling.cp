// packages/google-gax/src/bundling.cp
// Pure-CP port of `google-gax@6.18.0` `bundlingCalls/`:
// BundleDescriptor, BundleTask, BundleExecutor, and BundleApiCaller.

const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";

import { BundleOptions } from "./gax_settings.cp";

/// Describes how individual requests are bundled into a single batch RPC (`BundleDescriptor`).
pub struct BundleDescriptor {
    pub bundledField: string = "messages";
    pub requestDiscriminatorFields: []const string = &.{};
    pub subresponseField: string = "";
}

/// Compute a deterministic discriminator key from ordered field values (`computeBundleId` in `bundlingUtils.js`).
pub fn computeBundleId(alloc: std.mem.Allocator, values: []const string): []u8! {
    let out = OwnedBytes.init(alloc);
    try out.appendByte('[');
    let i: usize = 0;
    while (i < values.len) {
        if (i > 0) try out.appendByte(',');
        try out.appendByte('"');
        try out.appendSlice(values[i]);
        try out.appendByte('"');
        i += 1;
    }
    try out.appendByte(']');
    return out.toOwnedSlice();
}

/// Single caller request enqueued inside a `BundleTask`.
pub struct BundledItem {
    pub requestId: u64 = 0;
    pub elementCount: usize = 0;
    pub byteSize: usize = 0;
    pub payload: string = "";
    pub cancelled: bool = false;
}

/// Batch container accumulating elements up to threshold/limit (`Task` in `bundlingCalls/task.js`).
pub struct BundleTask {
    pub bundleId: string;
    pub items: ManagedVec<BundledItem>? = null;
    pub totalElements: usize;
    pub totalBytes: usize;
    pub createdAtMs: u64;
    pub dispatched: bool;

    pub static fn init(bundleId: string, nowMs: u64): BundleTask {
        return BundleTask{
            bundleId: bundleId,
            items: null,
            totalElements: 0,
            totalBytes: 0,
            createdAtMs: nowMs,
            dispatched: false,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        if (_.items != null) {
            const v = &_.items.?;
            v.deinit();
            _.items = null;
        }
    }

    /// Check if adding `(elemCount, byteSize)` would exceed hard limits.
    pub fn wouldExceedLimit(opts: BundleOptions, elemCount: usize, byteSize: usize): bool {
        if (opts.elementCountLimit > 0 && _.totalElements + elemCount > opts.elementCountLimit) return true;
        if (opts.requestByteLimit > 0 && _.totalBytes + byteSize > opts.requestByteLimit) return true;
        return false;
    }

    /// Check if this batch has reached a flush threshold.
    pub fn reachedThreshold(opts: BundleOptions, nowMs: u64): bool {
        if (opts.elementCountThreshold > 0 && _.totalElements >= opts.elementCountThreshold) return true;
        if (opts.requestByteThreshold > 0 && _.totalBytes >= opts.requestByteThreshold) return true;
        if (opts.delayThreshold > 0 && nowMs >= _.createdAtMs + opts.delayThreshold) return true;
        return false;
    }

    /// Append a request item into this batch.
    pub fn extend(*_, alloc: std.mem.Allocator, item: BundledItem): void! {
        if (_.items == null) {
            _.items = ManagedVec<BundledItem>.init(alloc);
        }
        const v = &_.items.?;
        try v.push(item);
        _.totalElements += item.elementCount;
        _.totalBytes += item.byteSize;
    }

    /// Cancel an enqueued request before dispatch; returns `true` if found and cancelled.
    pub fn cancelItem(*_, requestId: u64): bool {
        if (_.items != null) {
            const v = &_.items.?;
            const slice = v.asMutSlice();
            let i: usize = 0;
            while (i < slice.len) {
                if (slice[i].requestId == requestId && !slice[i].cancelled) {
                    slice[i].cancelled = true;
                    _.totalElements -= slice[i].elementCount;
                    _.totalBytes -= slice[i].byteSize;
                    return true;
                }
                i += 1;
            }
        }
        return false;
    }

    /// Count non-cancelled items ready to dispatch.
    pub fn activeItemCount(): usize {
        let cnt: usize = 0;
        if (_.items != null) {
            const slice = _.items.?.asSlice();
            let i: usize = 0;
            while (i < slice.len) {
                if (!slice[i].cancelled) cnt += 1;
                i += 1;
            }
        }
        return cnt;
    }

    /// Split a flat array of subresponses back into per-caller slices matching item `elementCount`.
    pub fn splitSubresponses(alloc: std.mem.Allocator, allResponses: []const string): ManagedVec<[]const string>! {
        let out = ManagedVec<[]const string>.init(alloc);
        errdefer out.deinit();
        let offset: usize = 0;
        if (_.items != null) {
            const slice = _.items.?.asSlice();
            let i: usize = 0;
            while (i < slice.len) {
                const it = slice[i];
                if (it.cancelled) {
                    try out.push(allResponses[offset..offset]);
                } else {
                    const end = if (offset + it.elementCount <= allResponses.len) offset + it.elementCount else allResponses.len;
                    try out.push(allResponses[offset..end]);
                    offset = end;
                }
                i += 1;
            }
        }
        return out;
    }
}

/// Result of scheduling an item in `BundleExecutor`.
pub enum ScheduleOutcome {
    Buffered = 0,
    ReadyToFlush = 1,
    FlushedPreviousAndBuffered = 2,
    RejectedExceedsLimit = 3,
}

/// Multi-key bundling scheduler (`BundleExecutor` in `bundlingCalls/bundleExecutor.js`).
pub struct BundleExecutor {
    pub options: BundleOptions;
    pub tasks: ManagedVec<BundleTask>? = null;
    pub flushedCount: u64;
    pub nextReqId: u64;

    pub static fn init(opts: BundleOptions): BundleExecutor {
        return BundleExecutor{
            options: opts,
            tasks: null,
            flushedCount: 0,
            nextReqId: 1,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.tasks != null) {
            const v = &_.tasks.?;
            const slice = v.asMutSlice();
            let i: usize = 0;
            while (i < slice.len) {
                slice[i].deinit(alloc);
                i += 1;
            }
            v.deinit();
            _.tasks = null;
        }
    }

    fn findTaskIndex(bundleId: string): usize? {
        if (_.tasks != null) {
            const slice = _.tasks.?.asSlice();
            let i: usize = 0;
            while (i < slice.len) {
                if (!slice[i].dispatched && std.mem.eql(u8, slice[i].bundleId, bundleId)) {
                    return i;
                }
                i += 1;
            }
        }
        return null;
    }

    /// Schedule one request into its discriminator bucket and report whether a flush is triggered.
    pub fn schedule(*_, alloc: std.mem.Allocator, bundleId: string, elemCount: usize, byteSize: usize, payload: string, nowMs: u64): ScheduleOutcome! {
        if (_.options.elementCountLimit > 0 && elemCount > _.options.elementCountLimit) {
            return ScheduleOutcome.RejectedExceedsLimit;
        }
        if (_.options.requestByteLimit > 0 && byteSize > _.options.requestByteLimit) {
            return ScheduleOutcome.RejectedExceedsLimit;
        }

        const rid = _.nextReqId;
        _.nextReqId += 1;
        const item = BundledItem{
            requestId: rid,
            elementCount: elemCount,
            byteSize: byteSize,
            payload: payload,
        };

        if (idx := _.findTaskIndex(bundleId)) {
            const v = &_.tasks.?;
            const slice = v.asMutSlice();
            if (slice[idx].wouldExceedLimit(_.options, elemCount, byteSize)) {
                slice[idx].dispatched = true;
                _.flushedCount += 1;
                let fresh = BundleTask.init(bundleId, nowMs);
                try fresh.extend(alloc, item);
                try v.push(fresh);
                return ScheduleOutcome.FlushedPreviousAndBuffered;
            }
            try slice[idx].extend(alloc, item);
            if (slice[idx].reachedThreshold(_.options, nowMs)) {
                slice[idx].dispatched = true;
                _.flushedCount += 1;
                return ScheduleOutcome.ReadyToFlush;
            }
            return ScheduleOutcome.Buffered;
        }

        let task = BundleTask.init(bundleId, nowMs);
        try task.extend(alloc, item);
        const ready = task.reachedThreshold(_.options, nowMs);
        if (ready) {
            task.dispatched = true;
            _.flushedCount += 1;
        }
        if (_.tasks == null) {
            _.tasks = ManagedVec<BundleTask>.init(alloc);
        }
        const v = &_.tasks.?;
        try v.push(task);
        return if (ready) ScheduleOutcome.ReadyToFlush else ScheduleOutcome.Buffered;
    }

    /// Flush all pending tasks whose `delayThreshold` has elapsed by `nowMs`.
    pub fn flushExpired(*_, nowMs: u64): usize {
        let flushed: usize = 0;
        if (_.tasks != null) {
            const v = &_.tasks.?;
            const slice = v.asMutSlice();
            let i: usize = 0;
            while (i < slice.len) {
                if (!slice[i].dispatched && slice[i].reachedThreshold(_.options, nowMs)) {
                    slice[i].dispatched = true;
                    _.flushedCount += 1;
                    flushed += 1;
                }
                i += 1;
            }
        }
        return flushed;
    }
}
