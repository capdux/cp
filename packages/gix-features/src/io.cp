// Unidirectional in-memory pipe utilities mirroring `crates.io/gix-features@0.50.0/src/io.rs`.
// Reuses `gix-utils` (`PipeChannel`, `PipeWriter`, `PipeReader`, `PipeEnds`, `unidirectionalPipe`).

const std = @import("std");
import { PipeChannel, PipeWriter, PipeReader, PipeEnds, unidirectionalPipe } from "gix-utils";

export { PipeChannel, PipeWriter, PipeReader, PipeEnds, unidirectionalPipe } from "gix-utils";

/// Status returned by `BoundedPipe` read/write operations.
pub enum PipeStatus {
    Ok,
    Closed,
    WouldBlock,
}

pub struct PipeOpResult {
    pub status: PipeStatus,
    pub bytes: usize,
}

/// Bounded ring-buffer unidirectional pipe supporting streaming producer/consumer backpressure.
pub struct BoundedPipe {
    alloc: std.mem.Allocator,
    buf: []u8,
    head: usize,
    tail: usize,
    len: usize,
    writer_closed: bool,
    reader_closed: bool,

    pub static fn init(alloc: std.mem.Allocator, cap_in: usize): !BoundedPipe {
        const cap = if (cap_in == 0) 4096 else cap_in;
        const mem = try unsafe { alloc.alloc(u8, cap) };
        return BoundedPipe {
            alloc: alloc,
            buf: mem,
            head: 0,
            tail: 0,
            len: 0,
            writer_closed: false,
            reader_closed: false,
        };
    }

    pub fn deinit(*_) {
        if (_.buf.len > 0) {
            unsafe { _.alloc.free(_.buf); }
            _.buf = _.buf[0..0];
        }
    }

    pub fn capacity(): usize {
        return _.buf.len;
    }

    pub fn available(): usize {
        return _.len;
    }

    pub fn freeSpace(): usize {
        return _.buf.len - _.len;
    }

    pub fn closeWriter(*_) {
        _.writer_closed = true;
    }

    pub fn closeReader(*_) {
        _.reader_closed = true;
    }

    pub fn write(*_, src: []const u8): PipeOpResult {
        if (_.reader_closed or _.writer_closed) {
            return PipeOpResult { status: PipeStatus.Closed, bytes: 0 };
        }
        const space = _.buf.len - _.len;
        if (space == 0) {
            return PipeOpResult { status: PipeStatus.WouldBlock, bytes: 0 };
        }
        const n = @min(src.len, space);
        let i: usize = 0;
        while (i < n) {
            _.buf[_.tail] = src[i];
            _.tail = (_.tail + 1) % _.buf.len;
            i += 1;
        }
        _.len += n;
        return PipeOpResult { status: PipeStatus.Ok, bytes: n };
    }

    pub fn read(*_, dst: []u8): PipeOpResult {
        if (_.len == 0) {
            if (_.writer_closed) return PipeOpResult { status: PipeStatus.Closed, bytes: 0 };
            return PipeOpResult { status: PipeStatus.WouldBlock, bytes: 0 };
        }
        const n = @min(dst.len, _.len);
        let i: usize = 0;
        while (i < n) {
            dst[i] = _.buf[_.head];
            _.head = (_.head + 1) % _.buf.len;
            i += 1;
        }
        _.len -= n;
        return PipeOpResult { status: PipeStatus.Ok, bytes: n };
    }
}
