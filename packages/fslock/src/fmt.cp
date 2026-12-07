// fslock/src/fmt.cp — Buffered lock-file writer for PID and diagnostic formatting.
// Mirrors upstream `fslock/src/fmt.rs` (16-byte stack buffer, flush-on-full, fsync-on-finish).

import { FileDesc, FsLockError, writeAll, fsync } from "./unix.cp";

const std = @import("std");

/// Stack buffer size matching upstream `fslock/src/fmt.rs::BUF_SIZE` (targeted at PID digits).
pub const BUF_SIZE: usize = 16;

/// Buffered Fmt-to-IO adapter that flushes automatically when full and `fsync`s on finish.
pub struct Adapter {
    desc: FileDesc,
    buffer: [BUF_SIZE]u8 = std.mem.zeroes([BUF_SIZE]u8),
    cursor: usize = 0,
    last_err: FsLockError? = null,

    /// Create a zeroed adapter targeting `desc`.
    pub static fn init(desc: FileDesc): Adapter {
        return Adapter {
            desc: desc,
            buffer: std.mem.zeroes([BUF_SIZE]u8),
            cursor: 0,
            last_err: null,
        };
    }

    /// Return how many buffered bytes are currently pending flush.
    pub fn pendingBytes(): usize {
        return _.cursor;
    }

    /// Return `true` if no write error has occurred.
    pub fn isOk(): bool {
        return _.last_err == null;
    }

    /// Flush buffered bytes to the underlying descriptor and reset the buffer.
    pub fn flush(*_): FsLockError!void {
        if (_.cursor == 0) return;
        writeAll(_.desc, _.buffer[0.._.cursor]) catch |e| {
            _.last_err = e;
            return e;
        };
        for (i of 0..BUF_SIZE) {
            _.buffer[i] = 0;
        }
        _.cursor = 0;
    }

    /// Append bytes into the buffer, flushing whenever the 16-byte buffer fills up.
    pub fn writeBytes(*_, data: []const u8): FsLockError!void {
        if (_.last_err != null) return _.last_err.?;
        let remaining = data;
        while (remaining.len > 0) {
            const avail = BUF_SIZE - _.cursor;
            const take = if (avail < remaining.len) avail else remaining.len;
            @memcpy(_.buffer[_.cursor .. _.cursor + take], remaining[0..take]);
            _.cursor += take;
            remaining = remaining[take..];
            if (_.cursor == BUF_SIZE) {
                try _.flush();
            }
        }
    }

    /// Append a string slice.
    pub fn writeStr(*_, text: []const u8): FsLockError!void {
        try _.writeBytes(text);
    }

    /// Append a single byte.
    pub fn writeByte(*_, b: u8): FsLockError!void {
        const single: [1]u8 = .{b};
        try _.writeBytes(&single);
    }

    /// Append an unsigned decimal integer.
    pub fn writeU64(*_, val: u64): FsLockError!void {
        let tmp: [32]u8 = undefined;
        const formatted = std.fmt.bufPrint(&tmp, "{d}", .{val}) catch return FsLockError.WriteFailed;
        try _.writeBytes(formatted);
    }

    /// Append a signed decimal integer.
    pub fn writeI64(*_, val: i64): FsLockError!void {
        let tmp: [32]u8 = undefined;
        const formatted = std.fmt.bufPrint(&tmp, "{d}", .{val}) catch return FsLockError.WriteFailed;
        try _.writeBytes(formatted);
    }

    /// Flush all remaining bytes and invoke `fsync` on the descriptor, returning any latched error.
    pub fn finish(*_): FsLockError!void {
        if (err := _.last_err) {
            return err;
        }
        try _.flush();
        try fsync(_.desc);
    }
}

/// Lightweight formatting writer bound to an open `FileDesc`, mirroring `fslock::fmt::Writer`.
pub struct Writer {
    desc: FileDesc,

    pub static fn init(desc: FileDesc): Writer {
        return Writer { desc: desc };
    }

    /// Write a raw string followed by flush + `fsync`.
    pub fn writeStr(text: []const u8): FsLockError!void {
        let adapter = Adapter.init(_.desc);
        try adapter.writeStr(text);
        try adapter.finish();
    }

    /// Write a string followed by a newline (`\n`), then flush + `fsync`.
    pub fn writeln(text: []const u8): FsLockError!void {
        let adapter = Adapter.init(_.desc);
        try adapter.writeStr(text);
        try adapter.writeByte('\n');
        try adapter.finish();
    }

    /// Write a process ID line (`"<pid>\n"`), matching `LockFile::lock_with_pid`.
    pub fn writePidLine(process_id: i64): FsLockError!void {
        let adapter = Adapter.init(_.desc);
        try adapter.writeI64(process_id);
        try adapter.writeByte('\n');
        try adapter.finish();
    }

    /// Write key=value diagnostic metadata line (`"<key>=<val>\n"`).
    pub fn writeKeyValueLine(key: []const u8, val: []const u8): FsLockError!void {
        let adapter = Adapter.init(_.desc);
        try adapter.writeStr(key);
        try adapter.writeByte('=');
        try adapter.writeStr(val);
        try adapter.writeByte('\n');
        try adapter.finish();
    }
}
