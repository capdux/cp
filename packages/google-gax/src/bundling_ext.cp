// packages/google-gax/src/bundling_ext.cp
// Extended bundling & flow-control utilities (`bundlingCalls/`):
// FlowController concurrency/byte semaphore, protobuf wire-size estimator, and partial-failure subresponse router.

const std = @import("std");
import { ManagedVec } from "cap:col";
import { Status } from "./status.cp";

/// Policy when `FlowController` capacity is exceeded (`LimitExceededBehavior`).
pub enum LimitExceededBehavior {
    Block = 0,
    ThrowException = 1,
    Ignore = 2,
}

/// Element and byte flow-control tracker for Pub/Sub & Cloud Logging batching.
pub struct FlowController {
    pub maxOutstandingElements: usize;
    pub maxOutstandingBytes: usize;
    pub behavior: LimitExceededBehavior;
    pub currentElements: usize;
    pub currentBytes: usize;
    pub rejectedCount: u64;
    pub peakElements: usize;
    pub peakBytes: usize;

    pub static fn init(maxElements: usize, maxBytes: usize, behavior: LimitExceededBehavior): FlowController {
        return FlowController{
            maxOutstandingElements: maxElements,
            maxOutstandingBytes: maxBytes,
            behavior: behavior,
            currentElements: 0,
            currentBytes: 0,
            rejectedCount: 0,
            peakElements: 0,
            peakBytes: 0,
        };
    }

    /// Attempt to reserve `(elements, bytes)` capacity; returns `true` if granted.
    pub fn tryAcquire(*_, elements: usize, bytes: usize): bool {
        if (_.behavior == LimitExceededBehavior.Ignore) {
            _.currentElements += elements;
            _.currentBytes += bytes;
            if (_.currentElements > _.peakElements) _.peakElements = _.currentElements;
            if (_.currentBytes > _.peakBytes) _.peakBytes = _.currentBytes;
            return true;
        }
        const elemExceed = _.maxOutstandingElements > 0 && (_.currentElements + elements > _.maxOutstandingElements);
        const byteExceed = _.maxOutstandingBytes > 0 && (_.currentBytes + bytes > _.maxOutstandingBytes);
        if (elemExceed || byteExceed) {
            _.rejectedCount += 1;
            return false;
        }
        _.currentElements += elements;
        _.currentBytes += bytes;
        if (_.currentElements > _.peakElements) _.peakElements = _.currentElements;
        if (_.currentBytes > _.peakBytes) _.peakBytes = _.currentBytes;
        return true;
    }

    /// Release previously reserved `(elements, bytes)` capacity after RPC completion.
    pub fn release(*_, elements: usize, bytes: usize) {
        _.currentElements = if (_.currentElements >= elements) _.currentElements - elements else 0;
        _.currentBytes = if (_.currentBytes >= bytes) _.currentBytes - bytes else 0;
    }

    pub fn utilizationPercent(): f64 {
        if (_.maxOutstandingBytes == 0) return 0.0;
        return (f64(_.currentBytes) / f64(_.maxOutstandingBytes)) * 100.0;
    }
}

/// Estimate Protobuf varint byte length for unsigned integer `v`.
pub fn estimateVarintSize(vIn: u64): usize {
    let v = vIn;
    let n: usize = 1;
    while (v >= 0x80) {
        v >>= 7;
        n += 1;
    }
    return n;
}

/// Estimate Protobuf wire size of a length-delimited field `(tag + length varint + payload)`.
pub fn estimateBytesFieldSize(fieldNumber: u32, payloadLen: usize): usize {
    const tagSize = estimateVarintSize((u64(fieldNumber) << 3) | 2);
    const lenSize = estimateVarintSize(u64(payloadLen));
    return tagSize + lenSize + payloadLen;
}

/// Per-element outcome inside a batched RPC response (supports partial failures).
pub struct SubresponseOutcome {
    pub callerId: u64 = 0,
    pub status: Status = Status.OK,
    pub responseId: string = "",
    pub errorMessage: string = "",
}

/// Routes batched RPC results back to individual callers and computes aggregate batch stats.
pub struct SubresponseRouter {
    pub outcomes: ManagedVec<SubresponseOutcome>? = null;

    pub static fn init(): SubresponseRouter {
        return SubresponseRouter{ outcomes: null };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        if (_.outcomes != null) {
            const v = &_.outcomes.?;
            v.deinit();
            _.outcomes = null;
        }
    }

    pub fn recordOk(*_, alloc: std.mem.Allocator, callerId: u64, responseId: string): void! {
        if (_.outcomes == null) {
            _.outcomes = ManagedVec<SubresponseOutcome>.init(alloc);
        }
        const v = &_.outcomes.?;
        try v.push(SubresponseOutcome{
            callerId: callerId,
            status: Status.OK,
            responseId: responseId,
        });
    }

    pub fn recordError(*_, alloc: std.mem.Allocator, callerId: u64, status: Status, errMsg: string): void! {
        if (_.outcomes == null) {
            _.outcomes = ManagedVec<SubresponseOutcome>.init(alloc);
        }
        const v = &_.outcomes.?;
        try v.push(SubresponseOutcome{
            callerId: callerId,
            status: status,
            errorMessage: errMsg,
        });
    }

    pub fn succeededCount(): usize {
        let cnt: usize = 0;
        if (_.outcomes != null) {
            const slice = _.outcomes.?.asSlice();
            let i: usize = 0;
            while (i < slice.len) {
                if (slice[i].status == Status.OK) cnt += 1;
                i += 1;
            }
        }
        return cnt;
    }

    pub fn failedCount(): usize {
        const total: usize = if (_.outcomes != null) _.outcomes.?.length() else 0;
        return total - _.succeededCount();
    }

    pub fn hasPartialFailure(): bool {
        const total: usize = if (_.outcomes != null) _.outcomes.?.length() else 0;
        const ok = _.succeededCount();
        return ok > 0 && ok < total;
    }
}
