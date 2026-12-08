// Safe Win32 HANDLE wrapper with portable in-memory I/O buffer backing
// mirroring `crates.io/miow@0.6.1/src/handle.rs`.

const std = @import("std");
import {
    INVALID_HANDLE_VALUE,
    WIN_TRUE,
    WIN_FALSE,
    MiowError,
    IoCountResult,
    OverlappedCountResult,
    ERROR_INVALID_HANDLE,
    ERROR_IO_INCOMPLETE,
    ERROR_NOT_ENOUGH_MEMORY,
} from "./constants.cp";
import { Overlapped, OverlappedState } from "./overlapped.cp";

let g_next_handle: usize = 0x1000_0001;

/// Allocates a unique non-zero portable handle ID.
pub fn allocHandle(): usize {
    const h = g_next_handle;
    g_next_handle += 1;
    return h;
}

/// Result of querying `GetOverlappedResult` on a `Handle`.
pub struct HandleOverlappedResult {
    pub err: MiowError,
    pub bytes: usize,

    pub static fn ok(n: usize): HandleOverlappedResult { return HandleOverlappedResult { err: MiowError.ok(), bytes: n }; }
    pub static fn failed(e: MiowError): HandleOverlappedResult { return HandleOverlappedResult { err: e, bytes: 0 }; }
    pub fn isOk(): bool { return _.err.isOk(); }
}

/// Portable wrapper around a Win32 `HANDLE` supporting synchronous and overlapped I/O.
pub struct Handle {
    pub raw_handle: usize,
    pub closed: bool,
    pub alloc: std.mem.Allocator?,
    pub read_buf: std.ArrayList(u8),
    pub read_pos: usize,
    pub write_buf: std.ArrayList(u8),
    pub read_offset: u64,
    pub write_offset: u64,

    pub static fn new(handle: usize): Handle {
        return Handle {
            raw_handle: handle,
            closed: false,
            alloc: null,
            read_buf: std.ArrayList(u8).empty,
            read_pos: 0,
            write_buf: std.ArrayList(u8).empty,
            read_offset: 0,
            write_offset: 0,
        };
    }

    pub static fn newBuffered(alloc: std.mem.Allocator): Handle {
        return Handle {
            raw_handle: allocHandle(),
            closed: false,
            alloc: alloc,
            read_buf: std.ArrayList(u8).empty,
            read_pos: 0,
            write_buf: std.ArrayList(u8).empty,
            read_offset: 0,
            write_offset: 0,
        };
    }

    pub fn deinit(*_) {
        if (a := _.alloc) {
            _.read_buf.deinit(a);
            _.write_buf.deinit(a);
            _.alloc = null;
        }
        _.closed = true;
    }

    pub fn raw(): usize { return _.raw_handle; }

    pub fn intoRaw(*_): usize {
        const ret = _.raw_handle;
        _.raw_handle = 0;
        _.closed = true;
        return ret;
    }

    pub fn isValid(): bool { return !_.closed and _.raw_handle != 0 and _.raw_handle != INVALID_HANDLE_VALUE; }
    pub fn close(*_) { _.closed = true; }

    /// Feeds incoming bytes into the handle's read queue.
    pub fn feedReadable(*_, data: []const u8): MiowError {
        if (!_.isValid()) return MiowError.fromOsError(ERROR_INVALID_HANDLE);
        const a = _.alloc ?? return MiowError.fromOsError(ERROR_NOT_ENOUGH_MEMORY);
        _.read_buf.appendSlice(a, data) catch return MiowError.fromOsError(ERROR_NOT_ENOUGH_MEMORY);
        return MiowError.ok();
    }

    pub fn readableLen(): usize {
        return if (_.read_pos >= _.read_buf.items.len) 0 else (_.read_buf.items.len - _.read_pos);
    }

    pub fn writtenBytes(): []const u8 { return _.write_buf.items; }
    pub fn clearWritten(*_) { _.write_buf.clearRetainingCapacity(); }

    /// Synchronous write (`WriteFile`).
    pub fn write(*_, buf: []const u8): IoCountResult {
        if (!_.isValid()) return IoCountResult.failed(MiowError.fromOsError(ERROR_INVALID_HANDLE));
        const capped: usize = if (buf.len > 0xFFFF_FFFF) 0xFFFF_FFFF else buf.len;
        if (a := _.alloc) {
            _.write_buf.appendSlice(a, buf[0..capped]) catch {
                return IoCountResult.failed(MiowError.fromOsError(ERROR_NOT_ENOUGH_MEMORY));
            };
        }
        _.write_offset += capped as u64;
        return IoCountResult.ok(capped);
    }

    /// Synchronous read (`ReadFile`).
    pub fn read(*_, buf: []u8): IoCountResult {
        if (!_.isValid()) return IoCountResult.failed(MiowError.fromOsError(ERROR_INVALID_HANDLE));
        const avail = _.readableLen();
        if (avail == 0 or buf.len == 0) return IoCountResult.ok(0);
        const capped: usize = if (buf.len > 0xFFFF_FFFF) 0xFFFF_FFFF else buf.len;
        const n: usize = if (avail < capped) avail else capped;
        std.mem.copyForwards(u8, buf[0..n], _.read_buf.items[_.read_pos .. _.read_pos + n]);
        _.read_pos += n;
        _.read_offset += n as u64;
        if (_.read_pos == _.read_buf.items.len) {
            _.read_buf.clearRetainingCapacity();
            _.read_pos = 0;
        }
        return IoCountResult.ok(n);
    }

    pub fn readOverlapped(*_, buf: []u8, overlapped: *Overlapped): OverlappedCountResult {
        return _.readOverlappedHelper(buf, overlapped, WIN_FALSE);
    }

    pub fn readOverlappedWait(*_, buf: []u8, overlapped: *Overlapped): IoCountResult {
        const res = _.readOverlappedHelper(buf, overlapped, WIN_TRUE);
        if (res.err.isErr()) return IoCountResult.failed(res.err);
        return IoCountResult.ok(res.bytes ?? 0);
    }

    pub fn readOverlappedHelper(*_, buf: []u8, overlapped: *Overlapped, wait: i32): OverlappedCountResult {
        if (!_.isValid()) {
            overlapped.markFailed(ERROR_INVALID_HANDLE);
            return OverlappedCountResult.failed(MiowError.fromOsError(ERROR_INVALID_HANDLE));
        }
        if (_.readableLen() == 0 and buf.len > 0 and wait == WIN_FALSE) {
            overlapped.markPending();
            return OverlappedCountResult.pending();
        }
        const r = _.read(buf);
        if (r.err.isErr()) {
            overlapped.markFailed(r.err.os_code);
            return OverlappedCountResult.failed(r.err);
        }
        overlapped.markCompleted(r.bytes, 0);
        if (wait == WIN_TRUE) { * = overlapped.consumeEventSignal(); }
        return OverlappedCountResult.immediate(r.bytes);
    }

    pub fn writeOverlapped(*_, buf: []const u8, overlapped: *Overlapped): OverlappedCountResult {
        return _.writeOverlappedHelper(buf, overlapped, WIN_FALSE);
    }

    pub fn writeOverlappedWait(*_, buf: []const u8, overlapped: *Overlapped): IoCountResult {
        const res = _.writeOverlappedHelper(buf, overlapped, WIN_TRUE);
        if (res.err.isErr()) return IoCountResult.failed(res.err);
        return IoCountResult.ok(res.bytes ?? 0);
    }

    pub fn writeOverlappedHelper(*_, buf: []const u8, overlapped: *Overlapped, wait: i32): OverlappedCountResult {
        if (!_.isValid()) {
            overlapped.markFailed(ERROR_INVALID_HANDLE);
            return OverlappedCountResult.failed(MiowError.fromOsError(ERROR_INVALID_HANDLE));
        }
        const w = _.write(buf);
        if (w.err.isErr()) {
            overlapped.markFailed(w.err.os_code);
            return OverlappedCountResult.failed(w.err);
        }
        overlapped.markCompleted(w.bytes, 0);
        if (wait == WIN_TRUE) { * = overlapped.consumeEventSignal(); }
        return OverlappedCountResult.immediate(w.bytes);
    }

    /// Queries the result of an overlapped operation (`GetOverlappedResult`).
    pub fn getOverlappedResult(overlapped: *Overlapped, wait: i32): HandleOverlappedResult {
        if (!_.isValid()) return HandleOverlappedResult.failed(MiowError.fromOsError(ERROR_INVALID_HANDLE));
        if (overlapped.state == OverlappedState.Pending) {
            if (wait == WIN_FALSE) return HandleOverlappedResult.failed(MiowError.fromOsError(ERROR_IO_INCOMPLETE));
            return HandleOverlappedResult.ok(overlapped.bytes_transferred);
        }
        if (overlapped.isFailed()) return HandleOverlappedResult.failed(overlapped.lastError());
        return HandleOverlappedResult.ok(overlapped.bytes_transferred);
    }
}
