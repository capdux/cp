// Framed, FramedRead, FramedWrite, FramedParts, and Fuse transport-codec adapters.
const std = @import("std");
import { BytesMut, INITIAL_CAPACITY, BACKPRESSURE_BOUNDARY, CodecError } from "./buffer.cp";

/// Combines a transport `T` and a codec `U` into a single paired value (mirrors upstream `Fuse`).
pub fn Fuse(comptime T: type, comptime U: type): type {
    return struct {
        pub t: T,
        pub u: U,

        pub static fn new(t: T, u: U): @This() {
            return .{ .t = t, .u = u };
        }

        pub fn io(): *const T {
            return &_.t;
        }

        pub fn ioMut(*_): *T {
            return &_.t;
        }

        pub fn codec(): *const U {
            return &_.u;
        }

        pub fn codecMut(*_): *U {
            return &_.u;
        }
    };
}

/// Deconstructed parts of a `Framed`, `FramedRead`, or `FramedWrite` allowing codec hot-swapping
/// without losing already-buffered read or write bytes.
pub fn FramedParts(comptime T: type, comptime U: type): type {
    return struct {
        pub io: T,
        pub codec: U,
        pub read_buffer: BytesMut,
        pub write_buffer: BytesMut,

        pub static fn new(io: T, codec: U): @This() {
            return .{
                .io = io,
                .codec = codec,
                .read_buffer = BytesMut.init(),
                .write_buffer = BytesMut.init(),
            };
        }

        pub fn deinitBuffers(*_, allocator: std.mem.Allocator) {
            _.read_buffer.deinit(allocator);
            _.write_buffer.deinit(allocator);
        }
    };
}

/// Buffered framed reader over an I/O source `T` and a decoder `D`.
pub fn FramedRead(comptime T: type, comptime D: type): type {
    return struct {
        pub inner: Fuse(T, D),
        pub buffer: BytesMut,
        pub eof: bool,
        pub is_readable: bool,

        pub static fn new(io_val: T, dec_val: D): @This() {
            return .{
                .inner = Fuse(T, D).new(io_val, dec_val),
                .buffer = BytesMut.init(),
                .eof = false,
                .is_readable = false,
            };
        }

        pub static fn withCapacity(allocator: std.mem.Allocator, io_val: T, dec_val: D, capacity: usize): @This()! {
            return .{
                .inner = Fuse(T, D).new(io_val, dec_val),
                .buffer = try BytesMut.withCapacity(allocator, capacity),
                .eof = false,
                .is_readable = false,
            };
        }

        pub static fn fromParts(parts: FramedParts(T, D)): @This() {
            const has_bytes = !parts.read_buffer.isEmpty();
            return .{
                .inner = Fuse(T, D).new(parts.io, parts.codec),
                .buffer = parts.read_buffer,
                .eof = false,
                .is_readable = has_bytes,
            };
        }

        pub fn deinit(*_, allocator: std.mem.Allocator) {
            _.buffer.deinit(allocator);
        }

        pub fn io(): *const T {
            return &_.inner.t;
        }

        pub fn ioMut(*_): *T {
            return &_.inner.t;
        }

        pub fn decoder(): *const D {
            return &_.inner.u;
        }

        pub fn decoderMut(*_): *D {
            return &_.inner.u;
        }

        pub fn readBuffer(): *const BytesMut {
            return &_.buffer;
        }

        pub fn readBufferMut(*_): *BytesMut {
            return &_.buffer;
        }

        pub fn intoParts(*_): FramedParts(T, D) {
            const out = FramedParts(T, D) {
                .io = _.inner.t,
                .codec = _.inner.u,
                .read_buffer = _.buffer,
                .write_buffer = BytesMut.init(),
            };
            _.buffer = BytesMut.init();
            return out;
        }

        pub fn intoInner(*_, allocator: std.mem.Allocator): T {
            _.buffer.deinit(allocator);
            return _.inner.t;
        }

        /// Reads from the underlying transport until the decoder yields a complete frame or EOF.
        pub fn next(*_, allocator: std.mem.Allocator): (([]u8)?)! {
            while (true) {
                if (_.is_readable) {
                    if (_.eof) {
                        const frame = try _.inner.u.decodeEof(allocator, &_.buffer);
                        return frame;
                    }
                    if (frame := try _.inner.u.decode(allocator, &_.buffer)) {
                        return frame;
                    }
                    _.is_readable = false;
                }

                if (_.eof) {
                    return null;
                }

                let tmp: [4096]u8 = undefined;
                const n = try _.inner.t.read(&tmp);
                if (n == 0) {
                    _.eof = true;
                    _.is_readable = true;
                } else {
                    try _.buffer.extendFromSlice(allocator, tmp[0..n]);
                    _.is_readable = true;
                }
            }
        }
    };
}

/// Buffered framed writer over an I/O sink `T` and an encoder `E`.
pub fn FramedWrite(comptime T: type, comptime E: type): type {
    return struct {
        pub inner: Fuse(T, E),
        pub buffer: BytesMut,
        pub backpressure_boundary: usize,

        pub static fn new(io_val: T, enc: E): @This() {
            return .{
                .inner = Fuse(T, E).new(io_val, enc),
                .buffer = BytesMut.init(),
                .backpressure_boundary = BACKPRESSURE_BOUNDARY,
            };
        }

        pub static fn withCapacity(allocator: std.mem.Allocator, io_val: T, enc: E, capacity: usize): @This()! {
            return .{
                .inner = Fuse(T, E).new(io_val, enc),
                .buffer = try BytesMut.withCapacity(allocator, capacity),
                .backpressure_boundary = BACKPRESSURE_BOUNDARY,
            };
        }

        pub static fn fromParts(parts: FramedParts(T, E)): @This() {
            return .{
                .inner = Fuse(T, E).new(parts.io, parts.codec),
                .buffer = parts.write_buffer,
                .backpressure_boundary = BACKPRESSURE_BOUNDARY,
            };
        }

        pub fn deinit(*_, allocator: std.mem.Allocator) {
            _.buffer.deinit(allocator);
        }

        pub fn io(): *const T {
            return &_.inner.t;
        }

        pub fn ioMut(*_): *T {
            return &_.inner.t;
        }

        pub fn encoder(): *const E {
            return &_.inner.u;
        }

        pub fn encoderMut(*_): *E {
            return &_.inner.u;
        }

        pub fn writeBuffer(): *const BytesMut {
            return &_.buffer;
        }

        pub fn writeBufferMut(*_): *BytesMut {
            return &_.buffer;
        }

        pub fn setBackpressureBoundary(*_, boundary: usize) {
            _.backpressure_boundary = boundary;
        }

        pub fn intoParts(*_): FramedParts(T, E) {
            const out = FramedParts(T, E) {
                .io = _.inner.t,
                .codec = _.inner.u,
                .read_buffer = BytesMut.init(),
                .write_buffer = _.buffer,
            };
            _.buffer = BytesMut.init();
            return out;
        }

        pub fn intoInner(*_, allocator: std.mem.Allocator): T {
            _.buffer.deinit(allocator);
            return _.inner.t;
        }

        /// Encodes `item` into the write buffer, flushing first if backpressure boundary is reached.
        pub fn feed(*_, allocator: std.mem.Allocator, item: []const u8)! {
            if (_.buffer.len() >= _.backpressure_boundary) {
                try _.flush(allocator);
            }
            try _.inner.u.encode(allocator, item, &_.buffer);
        }

        /// Flushes all buffered encoded bytes to the underlying transport.
        pub fn flush(*_, allocator: std.mem.Allocator)! {
            while (!_.buffer.isEmpty()) {
                const n = try _.inner.t.write(allocator, _.buffer.readable());
                if (n == 0) return error.WriteZero;
                _.buffer.advance(n);
            }
            try _.inner.t.flush();
        }

        /// Encodes `item` and immediately flushes it to the underlying transport.
        pub fn send(*_, allocator: std.mem.Allocator, item: []const u8)! {
            try _.feed(allocator, item);
            try _.flush(allocator);
        }

        /// Flushes all pending frames and closes the underlying transport.
        pub fn close(*_, allocator: std.mem.Allocator)! {
            try _.flush(allocator);
            try _.inner.t.close();
        }
    };
}

/// Unified bidirectional framed transport implementing both reading and writing with codec `U`.
pub fn Framed(comptime T: type, comptime U: type): type {
    return struct {
        pub inner: Fuse(T, U),
        pub read_buffer: BytesMut,
        pub write_buffer: BytesMut,
        pub eof: bool,
        pub is_readable: bool,
        pub backpressure_boundary: usize,

        pub static fn new(io_val: T, codec_val: U): @This() {
            return .{
                .inner = Fuse(T, U).new(io_val, codec_val),
                .read_buffer = BytesMut.init(),
                .write_buffer = BytesMut.init(),
                .eof = false,
                .is_readable = false,
                .backpressure_boundary = BACKPRESSURE_BOUNDARY,
            };
        }

        pub static fn fromParts(parts: FramedParts(T, U)): @This() {
            const has_read = !parts.read_buffer.isEmpty();
            return .{
                .inner = Fuse(T, U).new(parts.io, parts.codec),
                .read_buffer = parts.read_buffer,
                .write_buffer = parts.write_buffer,
                .eof = false,
                .is_readable = has_read,
                .backpressure_boundary = BACKPRESSURE_BOUNDARY,
            };
        }

        pub fn deinit(*_, allocator: std.mem.Allocator) {
            _.read_buffer.deinit(allocator);
            _.write_buffer.deinit(allocator);
        }

        pub fn io(): *const T {
            return &_.inner.t;
        }

        pub fn ioMut(*_): *T {
            return &_.inner.t;
        }

        pub fn codec(): *const U {
            return &_.inner.u;
        }

        pub fn codecMut(*_): *U {
            return &_.inner.u;
        }

        pub fn readBuffer(): *const BytesMut {
            return &_.read_buffer;
        }

        pub fn readBufferMut(*_): *BytesMut {
            return &_.read_buffer;
        }

        pub fn writeBuffer(): *const BytesMut {
            return &_.write_buffer;
        }

        pub fn writeBufferMut(*_): *BytesMut {
            return &_.write_buffer;
        }

        pub fn intoParts(*_): FramedParts(T, U) {
            const out = FramedParts(T, U) {
                .io = _.inner.t,
                .codec = _.inner.u,
                .read_buffer = _.read_buffer,
                .write_buffer = _.write_buffer,
            };
            _.read_buffer = BytesMut.init();
            _.write_buffer = BytesMut.init();
            return out;
        }

        pub fn intoInner(*_, allocator: std.mem.Allocator): T {
            _.read_buffer.deinit(allocator);
            _.write_buffer.deinit(allocator);
            return _.inner.t;
        }

        pub fn feed(*_, allocator: std.mem.Allocator, item: []const u8)! {
            if (_.write_buffer.len() >= _.backpressure_boundary) {
                try _.flush(allocator);
            }
            try _.inner.u.encode(allocator, item, &_.write_buffer);
        }

        pub fn flush(*_, allocator: std.mem.Allocator)! {
            while (!_.write_buffer.isEmpty()) {
                const n = try _.inner.t.write(allocator, _.write_buffer.readable());
                if (n == 0) return error.WriteZero;
                _.write_buffer.advance(n);
            }
            try _.inner.t.flush();
        }

        pub fn send(*_, allocator: std.mem.Allocator, item: []const u8)! {
            try _.feed(allocator, item);
            try _.flush(allocator);
        }

        pub fn close(*_, allocator: std.mem.Allocator)! {
            try _.flush(allocator);
            try _.inner.t.close();
        }

        pub fn next(*_, allocator: std.mem.Allocator): (([]u8)?)! {
            while (true) {
                if (_.is_readable) {
                    if (_.eof) {
                        return try _.inner.u.decodeEof(allocator, &_.read_buffer);
                    }
                    if (frame := try _.inner.u.decode(allocator, &_.read_buffer)) {
                        return frame;
                    }
                    _.is_readable = false;
                }

                if (_.eof) {
                    return null;
                }

                let tmp: [4096]u8 = undefined;
                const n = try _.inner.t.read(&tmp);
                if (n == 0) {
                    _.eof = true;
                    _.is_readable = true;
                } else {
                    try _.read_buffer.extendFromSlice(allocator, tmp[0..n]);
                    _.is_readable = true;
                }
            }
        }

        /// Resets the EOF flag after appending more input to the underlying transport.
        pub fn resetEof(*_) {
            _.eof = false;
        }
    };
}
