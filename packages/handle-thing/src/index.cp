// Source: npm/handle-thing@2.0.1 (https://github.com/indutny/handle-thing, MIT) | Upstream LOC: 311 -> CP LOC: 263 (84.6%)
// Libuv-style stream handle wrapper with pending request queue, readStart/readStop, writeBuffer, and shutdown.

const std = @import("std");
import * as queue_mod from "./queue.cp";

pub const ReqKind = queue_mod.ReqKind;
pub const PendingReq = queue_mod.PendingReq;
pub const ReqQueue = queue_mod.ReqQueue;

pub const UV_EOF: i32 = -4095;
pub const UV_ECONNRESET: i32 = -4077;
pub const UV_ECANCELED: i32 = -4081;
pub const HANDLE_MODE: []const u8 = "modern";

pub struct HandleOptions {
    pub get_peer_name: ([]const u8)? = null;
    pub get_sock_name: ([]const u8)? = null;
}

pub const OnReadFn = *const fn (i32, []const u8) void;

/// Libuv-compatible stream handle managing flowing/reading state, buffered writes, and graceful shutdown.
pub struct Handle {
    pub options: HandleOptions;
    pub has_stream: bool;
    pub flowing: bool;
    pub reading: bool;
    pub closed: bool;
    pub shutdown_requested: bool;
    pub write_queue_size: usize;
    pub bytes_written: usize;
    pub bytes_read: usize;
    pub canceled_count: usize;
    pub completed_count: usize;
    pub pending: ReqQueue;
    pub write_buffer: std.ArrayList(u8);
    pub onread: OnReadFn?;

    pub static fn init(has_stream: bool, options: HandleOptions): Handle {
        return Handle{
            options: options,
            has_stream: has_stream,
            flowing: false,
            reading: false,
            closed: false,
            shutdown_requested: false,
            write_queue_size: 0,
            bytes_written: 0,
            bytes_read: 0,
            canceled_count: 0,
            completed_count: 0,
            pending: ReqQueue.init(),
            write_buffer: std.ArrayList(u8).empty,
            onread: null,
        };
    }

    pub static fn create(has_stream: bool, options: HandleOptions): Handle {
        return Handle.init(has_stream, options);
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.pending.deinit(allocator);
        _.write_buffer.deinit(allocator);
    }

    /// Attach a stream to a handle created with `has_stream = false` (can only be called once).
    pub fn setStream(*_): !void {
        if (_.has_stream) return error.StreamAlreadySet;
        _.has_stream = true;
        if (_.reading && !_.flowing) _.flowing = true;
    }

    /// Start reading from the underlying stream (matches `Handle.prototype.readStart`).
    pub fn readStart(*_): i32 {
        _.reading = true;
        if (!_.has_stream) return 0;
        if (!_.flowing) _.flowing = true;
        return 0;
    }

    /// Pause reading from the underlying stream (matches `Handle.prototype.readStop`).
    pub fn readStop(*_): i32 {
        _.reading = false;
        return 0;
    }

    /// Deliver an incoming data chunk from the underlying stream to `onread`.
    pub fn pushData(*_, chunk: []const u8) {
        if (!_.reading || _.closed) return;
        _.bytes_read += chunk.len;
        if (cb := _.onread) cb(@intCast(chunk.len), chunk);
    }

    /// Deliver EOF from the underlying stream to `onread`.
    pub fn pushEof(*_) {
        if (_.closed) return;
        if (cb := _.onread) cb(UV_EOF, "");
    }

    /// Enqueue a write buffer onto the handle and flush into `write_buffer` when stream is attached.
    pub fn writeBuffer(*_, allocator: std.mem.Allocator, data: []const u8): !u64 {
        if (_.closed) return error.HandleClosed;
        const req_id = try _.pending.append(allocator, ReqKind.Write, data.len);
        _.write_queue_size += data.len;
        try _.write_buffer.appendSlice(allocator, data);
        if (_.has_stream) {
            if (req := _.pending.dequeueById(req_id)) {
                _.write_queue_size -= req.bytes;
                _.bytes_written += req.bytes;
                _.completed_count += 1;
            }
        }
        return req_id;
    }

    /// Enqueue a UTF-8 string write (mirrors `writeUtf8String`).
    pub fn writeUtf8String(*_, allocator: std.mem.Allocator, text: []const u8): !u64 {
        return _.writeBuffer(allocator, text);
    }

    /// Enqueue an ASCII string write (mirrors `writeAsciiString`).
    pub fn writeAsciiString(*_, allocator: std.mem.Allocator, text: []const u8): !u64 {
        return _.writeBuffer(allocator, text);
    }

    /// Request graceful stream shutdown, completing immediately if stream is attached.
    pub fn shutdown(*_, allocator: std.mem.Allocator): !u64 {
        _.shutdown_requested = true;
        const req_id = try _.pending.append(allocator, ReqKind.Shutdown, 0);
        if (_.has_stream) {
            if (_.pending.dequeueById(req_id) != null) {
                _.completed_count += 1;
            }
        }
        return req_id;
    }

    /// Close the handle, canceling all remaining pending requests with `UV_ECANCELED`.
    pub fn close(*_) {
        if (_.closed) return;
        _.closed = true;
        while (req := _.pending.dequeueFirst()) {
            * = req;
            _.canceled_count += 1;
        }
        _.write_queue_size = 0;
        if (_.reading) {
            if (cb := _.onread) cb(UV_ECONNRESET, "");
        }
        * = _.readStop();
    }

    /// Return configured peer name or empty string.
    pub fn getPeerName(): []const u8 {
        return _.options.get_peer_name orelse "";
    }

    /// Return configured socket name or empty string.
    pub fn getSockName(): []const u8 {
        return _.options.get_sock_name orelse "";
    }

    /// Enqueue a Latin-1 string write (mirrors `writeLatin1String`).
    pub fn writeLatin1String(*_, allocator: std.mem.Allocator, text: []const u8): !u64 {
        return _.writeBuffer(allocator, text);
    }

    /// Enqueue a UCS-2 / UTF-16 byte buffer write (mirrors `writeUcs2String`).
    pub fn writeUcs2String(*_, allocator: std.mem.Allocator, data: []const u8): !u64 {
        return _.writeBuffer(allocator, data);
    }

    /// Return true if the handle is currently reading from its stream.
    pub fn isReading(): bool {
        return _.reading && !_.closed;
    }

    /// Return true if the handle is in flowing mode.
    pub fn isFlowing(): bool {
        return _.flowing && !_.closed;
    }
}
