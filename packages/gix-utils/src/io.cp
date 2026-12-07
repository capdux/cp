// packages/gix-utils/src/io.cp — Unidirectional byte pipe (mirrors gix_utils::io::pipe)

const std = @import("std");
import { Vec } from "cap:collections";

/// Shared ring/queue storage backing a unidirectional byte pipe.
pub struct PipeChannel {
    alloc: std.mem.Allocator = std.heap.page_allocator;
    buf: Vec<u8> = Vec.new();
    read_pos: usize = 0;
    closed: bool = false;
    max_in_flight: usize = 0;

    pub static fn init(alloc: std.mem.Allocator, in_flight_writes: usize): PipeChannel {
        return PipeChannel {
            alloc: alloc,
            buf: Vec.new(),
            read_pos: 0,
            closed: false,
            max_in_flight: in_flight_writes,
        };
    }

    pub fn deinit(*_) {
        _.buf.deinit();
    }

    pub fn close(*_) {
        _.closed = true;
    }

    pub fn available(): usize {
        return _.buf.len - _.read_pos;
    }
}

/// Write-end of a unidirectional byte pipe (`gix_utils::io::pipe::Writer`).
pub struct PipeWriter {
    channel: *PipeChannel;

    pub fn write(*_, data: []const u8): usize? {
        if (_.channel.closed) return null;
        for (i of 0..data.len) {
            _.channel.buf.push(data[i]);
        }
        return data.len;
    }

    pub fn flush(*_): bool {
        return !_.channel.closed;
    }

    pub fn close(*_) {
        _.channel.close();
    }
}

/// Read-end of a unidirectional byte pipe (`gix_utils::io::pipe::Reader`).
pub struct PipeReader {
    channel: *PipeChannel;

    pub fn fillBuf(): []const u8 {
        return _.channel.buf.asSlice()[_.channel.read_pos..];
    }

    pub fn consume(*_, amt: usize) {
        const avail = _.channel.available();
        _.channel.read_pos += if (amt < avail) amt else avail;
        if (_.channel.read_pos == _.channel.buf.len) {
            _.channel.buf.clear();
            _.channel.read_pos = 0;
        }
    }

    pub fn read(*_, out: []u8): usize {
        const avail = _.channel.available();
        const n = if (avail < out.len) avail else out.len;
        if (n > 0) {
            const slice = _.channel.buf.asSlice();
            @memcpy(out[0..n], slice[_.channel.read_pos .. _.channel.read_pos + n]);
            _.consume(n);
        }
        return n;
    }
}

/// Pair of `(writer, reader)` attached to a `PipeChannel`.
pub struct PipeEnds {
    pub writer: PipeWriter;
    pub reader: PipeReader;
}

/// Create `(writer, reader)` ends attached to `channel` (`gix_utils::io::pipe::unidirectional`).
pub fn unidirectionalPipe(channel: *PipeChannel): PipeEnds {
    return PipeEnds {
        writer: PipeWriter { channel: channel },
        reader: PipeReader { channel: channel },
    };
}
