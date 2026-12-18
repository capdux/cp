// packages/google-gax/src/longrunning.cp
// Pure-CP port of `google-gax@6.18.0` `longRunningCalls/` and `operationsClient.js`.

const std = @import("std");
import { Status, GoogleError } from "./status.cp";
import { BackoffSettings } from "./gax_settings.cp";

/// `google.longrunning.Operation` representation (`longrunning.js`).
pub struct LongRunningOperation {
    pub name: string = "";
    pub metadataTypeUrl: string = "";
    pub metadataPayload: string = "";
    pub done: bool = false;
    pub hasError: bool = false;
    pub errorCode: Status = Status.OK;
    pub errorMessage: string = "";
    pub responseTypeUrl: string = "";
    pub responsePayload: string = "";

    pub fn isSucceeded(): bool {
        return _.done && !_.hasError;
    }

    pub fn isFailed(): bool {
        return _.done && _.hasError;
    }

    pub fn toError(): GoogleError? {
        if (!_.hasError) return null;
        return GoogleError.init(_.errorCode, _.errorMessage);
    }
}

/// Descriptor for decoding LRO `response` and `metadata` `google.protobuf.Any` payloads (`LongRunningDescriptor`).
pub struct LongRunningDescriptor {
    pub responseTypeName: string = "";
    pub metadataTypeName: string = "";
}

/// Polling state machine for a `google.longrunning.Operation` (`Operation` in `longrunning.js`).
pub struct OperationPoller {
    pub latest: LongRunningOperation;
    pub backoff: BackoffSettings;
    pub currentPollDelayMs: u64;
    pub pollCount: u32;
    pub startedAtMs: u64;
    pub cancelled: bool;

    pub static fn init(initialOp: LongRunningOperation, backoff: BackoffSettings, nowMs: u64): OperationPoller {
        return OperationPoller{
            latest: initialOp,
            backoff: backoff,
            currentPollDelayMs: if (backoff.initialRetryDelayMillis > 0) backoff.initialRetryDelayMillis else 500,
            pollCount: 0,
            startedAtMs: nowMs,
            cancelled: false,
        };
    }

    /// Update poller with a freshly fetched `LongRunningOperation` snapshot (`getOperation`).
    pub fn update(*_, op: LongRunningOperation) {
        _.latest = op;
        _.pollCount += 1;
        const nextF = f64(_.currentPollDelayMs) * _.backoff.retryDelayMultiplier;
        const nextU: u64 = u64(nextF);
        _.currentPollDelayMs = if (nextU > _.backoff.maxRetryDelayMillis) _.backoff.maxRetryDelayMillis else nextU;
    }

    /// Check whether polling should continue (returns next sleep delay in ms, or `null` if finished/expired/cancelled).
    pub fn nextPollDelayMs(nowMs: u64): u64? {
        if (_.cancelled || _.latest.done) return null;
        if (_.backoff.totalTimeoutMillis > 0 && nowMs >= _.startedAtMs + _.backoff.totalTimeoutMillis) {
            return null;
        }
        return _.currentPollDelayMs;
    }

    pub fn cancel(*_) {
        _.cancelled = true;
    }
}

/// In-memory `google.longrunning.Operations` client facade (`src/operationsClient.js`).
pub struct OperationsClient {
    pub operations: std.ArrayListUnmanaged(LongRunningOperation);

    pub static fn init(): OperationsClient {
        return OperationsClient{ operations: .empty };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.operations.deinit(alloc);
    }

    pub fn upsertOperation(*_, alloc: std.mem.Allocator, op: LongRunningOperation): void! {
        let i: usize = 0;
        while (i < _.operations.items.len) {
            if (std.mem.eql(u8, _.operations.items[i].name, op.name)) {
                _.operations.items[i] = op;
                return;
            }
            i += 1;
        }
        try _.operations.append(alloc, op);
    }

    pub fn getOperation(name: string): LongRunningOperation? {
        let i: usize = 0;
        while (i < _.operations.items.len) {
            if (std.mem.eql(u8, _.operations.items[i].name, name)) {
                return _.operations.items[i];
            }
            i += 1;
        }
        return null;
    }

    pub fn cancelOperation(*_, name: string): bool {
        let i: usize = 0;
        while (i < _.operations.items.len) {
            if (std.mem.eql(u8, _.operations.items[i].name, name)) {
                _.operations.items[i].done = true;
                _.operations.items[i].hasError = true;
                _.operations.items[i].errorCode = Status.CANCELLED;
                _.operations.items[i].errorMessage = "Operation cancelled";
                return true;
            }
            i += 1;
        }
        return false;
    }

    pub fn deleteOperation(*_, name: string): bool {
        let i: usize = 0;
        while (i < _.operations.items.len) {
            if (std.mem.eql(u8, _.operations.items[i].name, name)) {
                * = _.operations.swapRemove(i);
                return true;
            }
            i += 1;
        }
        return false;
    }

    /// List operations matching a name prefix (`listOperations`).
    pub fn listOperations(alloc: std.mem.Allocator, namePrefix: string): std.ArrayListUnmanaged(LongRunningOperation)! {
        let out: std.ArrayListUnmanaged(LongRunningOperation) = .empty;
        errdefer out.deinit(alloc);
        let i: usize = 0;
        while (i < _.operations.items.len) {
            if (namePrefix.len == 0 || std.mem.startsWith(u8, _.operations.items[i].name, namePrefix)) {
                try out.append(alloc, _.operations.items[i]);
            }
            i += 1;
        }
        return out;
    }
}
