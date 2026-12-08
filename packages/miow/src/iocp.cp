// Bindings and portable implementation of Windows I/O Completion Ports (IOCP)
// mirroring `crates.io/miow@0.6.1/src/iocp.rs`.

const std = @import("std");
import {
    INVALID_HANDLE_VALUE,
    MiowError,
    DurationSpec,
    dur2ms,
    ERROR_INVALID_HANDLE,
    ERROR_INVALID_PARAMETER,
    ERROR_NOT_ENOUGH_MEMORY,
    ERROR_OPERATION_ABORTED,
    WAIT_TIMEOUT,
} from "./constants.cp";
import { Handle, allocHandle } from "./handle.cp";

/// Win32 `OVERLAPPED_ENTRY` completion record layout.
pub struct OverlappedEntry {
    pub lp_completion_key: usize,
    pub lp_overlapped: usize,
    pub internal: usize,
    pub dw_number_of_bytes_transferred: u32,

    pub static fn zero(): OverlappedEntry {
        return OverlappedEntry {
            lp_completion_key: 0,
            lp_overlapped: 0,
            internal: 0,
            dw_number_of_bytes_transferred: 0,
        };
    }
}

/// A status message received from or posted to an I/O completion port.
pub struct CompletionStatus {
    pub inner: OverlappedEntry,

    /// Creates a new completion status with the provided parameters.
    pub static fn new(bytes: u32, key: usize, ov_ptr: usize): CompletionStatus {
        return CompletionStatus {
            inner: OverlappedEntry {
                lp_completion_key: key,
                lp_overlapped: ov_ptr,
                internal: 0,
                dw_number_of_bytes_transferred: bytes,
            },
        };
    }

    pub static fn fromEntry(raw_entry: OverlappedEntry): CompletionStatus {
        return CompletionStatus { inner: raw_entry };
    }

    pub static fn zero(): CompletionStatus {
        return CompletionStatus.new(0, 0, 0);
    }

    pub fn bytesTransferred(): u32 { return _.inner.dw_number_of_bytes_transferred; }
    pub fn token(): usize { return _.inner.lp_completion_key; }
    pub fn overlapped(): usize { return _.inner.lp_overlapped; }
    pub fn entry(): OverlappedEntry { return _.inner; }
    pub fn internal(): usize { return _.inner.internal; }

    pub fn isZero(): bool {
        return _.inner.dw_number_of_bytes_transferred == 0
            and _.inner.lp_completion_key == 0
            and _.inner.lp_overlapped == 0
            and _.inner.internal == 0;
    }
}

/// Association record binding a handle or socket to a completion key token.
pub struct PortAssociation {
    pub raw_id: usize,
    pub token: usize,
    pub is_socket: bool,
}

/// Result of `CompletionPort.get`.
pub struct CompletionGetResult {
    pub err: MiowError,
    pub status: CompletionStatus,

    pub static fn ok(status: CompletionStatus): CompletionGetResult {
        return CompletionGetResult { err: MiowError.ok(), status: status };
    }
    pub static fn failed(err: MiowError): CompletionGetResult {
        return CompletionGetResult { err: err, status: CompletionStatus.zero() };
    }
    pub fn isOk(): bool { return _.err.isOk(); }
}

/// Result of `CompletionPort.getMany`.
pub struct CompletionGetManyResult {
    pub err: MiowError,
    pub count: usize,

    pub static fn ok(count: usize): CompletionGetManyResult {
        return CompletionGetManyResult { err: MiowError.ok(), count: count };
    }
    pub static fn failed(err: MiowError): CompletionGetManyResult {
        return CompletionGetManyResult { err: err, count: 0 };
    }
    pub fn isOk(): bool { return _.err.isOk(); }
}

/// A portable I/O Completion Port (`CompletionPort`) supporting handle/socket
/// association, FIFO completion status posting, single/batch dequeuing,
/// and timeout/abort semantics matching Windows IOCP.
pub struct CompletionPort {
    pub handle: Handle,
    pub alloc: std.mem.Allocator,
    pub concurrency_threads: u32,
    pub associations: std.ArrayList(PortAssociation),
    pub queue: std.ArrayList(CompletionStatus),
    pub queue_head: usize,
    pub total_posted: u64,
    pub total_dequeued: u64,

    pub static fn new(alloc: std.mem.Allocator, threads: u32): CompletionPort {
        return CompletionPort {
            handle: Handle.new(allocHandle()),
            alloc: alloc,
            concurrency_threads: threads,
            associations: std.ArrayList(PortAssociation).empty,
            queue: std.ArrayList(CompletionStatus).empty,
            queue_head: 0,
            total_posted: 0,
            total_dequeued: 0,
        };
    }

    pub static fn fromRawHandle(alloc: std.mem.Allocator, raw_handle: usize, threads: u32): CompletionPort {
        return CompletionPort {
            handle: Handle.new(raw_handle),
            alloc: alloc,
            concurrency_threads: threads,
            associations: std.ArrayList(PortAssociation).empty,
            queue: std.ArrayList(CompletionStatus).empty,
            queue_head: 0,
            total_posted: 0,
            total_dequeued: 0,
        };
    }

    pub fn deinit(*_) {
        _.associations.deinit(_.alloc);
        _.queue.deinit(_.alloc);
        _.handle.close();
    }

    pub fn asRawHandle(): usize { return _.handle.raw(); }
    pub fn intoRawHandle(*_): usize { return _.handle.intoRaw(); }
    pub fn concurrency(): u32 { return _.concurrency_threads; }

    pub fn addHandle(*_, key: usize, raw_handle: usize): MiowError {
        return _.addEntry(key, raw_handle, false);
    }

    pub fn addSocket(*_, key: usize, raw_socket: usize): MiowError {
        return _.addEntry(key, raw_socket, true);
    }

    fn addEntry(*_, key: usize, raw_id: usize, is_socket: bool): MiowError {
        if (!_.handle.isValid() or raw_id == 0 or raw_id == INVALID_HANDLE_VALUE) {
            return MiowError.fromOsError(ERROR_INVALID_HANDLE);
        }
        let i: usize = 0;
        while (i < _.associations.items.len) {
            if (_.associations.items[i].raw_id == raw_id) {
                return MiowError.fromOsError(ERROR_INVALID_PARAMETER);
            }
            i += 1;
        }
        _.associations.append(_.alloc, PortAssociation {
            raw_id: raw_id,
            token: key,
            is_socket: is_socket,
        }) catch return MiowError.fromOsError(ERROR_NOT_ENOUGH_MEMORY);
        return MiowError.ok();
    }

    pub fn lookupToken(raw_id: usize): usize? {
        let i: usize = 0;
        while (i < _.associations.items.len) {
            if (_.associations.items[i].raw_id == raw_id) return _.associations.items[i].token;
            i += 1;
        }
        return null;
    }

    pub fn removeAssociation(*_, raw_id: usize): bool {
        let i: usize = 0;
        while (i < _.associations.items.len) {
            if (_.associations.items[i].raw_id == raw_id) {
                * = _.associations.orderedRemove(i);
                return true;
            }
            i += 1;
        }
        return false;
    }

    pub fn associatedCount(): usize { return _.associations.items.len; }
    pub fn pendingCount(): usize {
        return if (_.queue_head >= _.queue.items.len) 0 else (_.queue.items.len - _.queue_head);
    }

    /// Posts a completion status onto this port (`PostQueuedCompletionStatus`).
    pub fn post(*_, status: CompletionStatus): MiowError {
        if (!_.handle.isValid()) return MiowError.fromOsError(ERROR_INVALID_HANDLE);
        _.queue.append(_.alloc, status) catch return MiowError.fromOsError(ERROR_NOT_ENOUGH_MEMORY);
        _.total_posted += 1;
        return MiowError.ok();
    }

    /// Posts a completion status for an associated handle/socket if registered.
    pub fn postForHandle(*_, raw_id: usize, bytes: u32, ov_ptr: usize): MiowError {
        if (tok := _.lookupToken(raw_id)) {
            return _.post(CompletionStatus.new(bytes, tok, ov_ptr));
        }
        return MiowError.ok();
    }

    /// Dequeues a single completion status (`GetQueuedCompletionStatus`).
    pub fn get(*_, timeout: DurationSpec?): CompletionGetResult {
        if (!_.handle.isValid()) return CompletionGetResult.failed(MiowError.fromOsError(ERROR_OPERATION_ABORTED));
        if (_.pendingCount() == 0) {
            * = dur2ms(timeout);
            return CompletionGetResult.failed(MiowError.fromOsError(WAIT_TIMEOUT));
        }
        const status = _.queue.items[_.queue_head];
        _.queue_head += 1;
        _.total_dequeued += 1;
        _.compactQueue();
        return CompletionGetResult.ok(status);
    }

    /// Dequeues up to `list.len` completion statuses (`GetQueuedCompletionStatusEx`).
    pub fn getMany(*_, list: []CompletionStatus, timeout: DurationSpec?): CompletionGetManyResult {
        if (!_.handle.isValid()) return CompletionGetManyResult.failed(MiowError.fromOsError(ERROR_OPERATION_ABORTED));
        if (list.len == 0) return CompletionGetManyResult.failed(MiowError.fromOsError(ERROR_INVALID_PARAMETER));
        const avail = _.pendingCount();
        if (avail == 0) {
            * = dur2ms(timeout);
            return CompletionGetManyResult.failed(MiowError.fromOsError(WAIT_TIMEOUT));
        }
        const cap_len: usize = if (list.len > 0xFFFF_FFFF) 0xFFFF_FFFF else list.len;
        const take: usize = if (avail < cap_len) avail else cap_len;
        let i: usize = 0;
        while (i < take) {
            list[i] = _.queue.items[_.queue_head + i];
            i += 1;
        }
        _.queue_head += take;
        _.total_dequeued += take as u64;
        _.compactQueue();
        return CompletionGetManyResult.ok(take);
    }

    pub fn close(*_) { _.handle.close(); }

    fn compactQueue(*_) {
        if (_.queue_head >= _.queue.items.len) {
            _.queue.clearRetainingCapacity();
            _.queue_head = 0;
        } else if (_.queue_head >= 64 and _.queue_head * 2 >= _.queue.items.len) {
            const rem = _.queue.items.len - _.queue_head;
            std.mem.copyForwards(CompletionStatus, _.queue.items[0..rem], _.queue.items[_.queue_head.._.queue.items.len]);
            _.queue.items.len = rem;
            _.queue_head = 0;
        }
    }
}
