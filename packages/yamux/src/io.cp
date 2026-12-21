// Streaming Frame I/O state machine (`frame/io.rs`) and `TaggedStream` (`tagged_stream.rs`).

const std = @import("std");
import { FrameDecodeError } from "./error.cp";
import {
    HEADER_SIZE,
    Tag,
    StreamId,
    Header,
    Frame,
    DecodeFrameResult,
    DEFAULT_MAX_FRAME_SIZE,
    emptyFrameBody,
} from "./frame.cp";

/// Incremental read state machine mirroring `yamux::frame::io::ReadState`.
pub enum ReadState {
    /// Ready to begin reading a new 12-byte header.
    init: void,
    /// Reading the 12-byte header into `buf[0..offset]`.
    header: struct {
        buf: [HEADER_SIZE]u8,
        offset: usize,
    },
    /// Reading the data frame body into `body[0..offset]`.
    body: struct {
        header: Header,
        body: []u8,
        offset: usize,
    },
}

/// Incremental write state machine mirroring `yamux::frame::io::WriteState`.
pub enum WriteState {
    /// No frame currently being serialized.
    idle: void,
    /// Writing the 12-byte header bytes `hdr_buf[offset..12]`.
    writing_header: struct {
        hdr_buf: [HEADER_SIZE]u8,
        offset: usize,
        body: []u8,
    },
    /// Writing the data payload `body[offset..body.len]`.
    writing_body: struct {
        body: []u8,
        offset: usize,
    },
}

/// Low-level non-blocking frame reader/writer state machine (`frame/io.rs`).
pub struct FrameIo {
    pub read_state: ReadState,
    pub write_state: WriteState,
    pub max_frame_size: usize,
    pub bytes_read_total: u64,
    pub bytes_written_total: u64,
    pub frames_read_total: u64,
    pub frames_written_total: u64,

    pub static fn init(max_frame_size: usize): FrameIo {
        return FrameIo {
            read_state: ReadState.init,
            write_state: WriteState.idle,
            max_frame_size: max_frame_size,
            bytes_read_total: 0,
            bytes_written_total: 0,
            frames_read_total: 0,
            frames_written_total: 0,
        };
    }

    pub static fn initDefault(): FrameIo {
        return FrameIo.init(DEFAULT_MAX_FRAME_SIZE);
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        switch (_.read_state) {
            .body => |b| {
                if (b.body.len > 0) unsafe { alloc.free(b.body); }
            },
            else => {},
        }
        _.read_state = ReadState.init;
        switch (_.write_state) {
            .writing_header => |wh| {
                if (wh.body.len > 0) unsafe { alloc.free(wh.body); }
            },
            .writing_body => |wb| {
                if (wb.body.len > 0) unsafe { alloc.free(wb.body); }
            },
            .idle => {},
        }
        _.write_state = WriteState.idle;
    }

    /// Returns `true` if a frame is currently queued/in-flight for writing.
    pub fn hasPendingWrite(): bool {
        return switch (_.write_state) {
            .idle => false,
            else => true,
        };
    }

    /// Starts writing `frame` into the write state machine (taking ownership of `frame.body`).
    pub fn startWrite(*_, frame: *Frame): bool {
        if (_.hasPendingWrite()) return false;
        const hdr_bytes = frame.header.encode();
        const owned_body = frame.body;
        frame.body = emptyFrameBody();
        _.write_state = WriteState {
            writing_header: .{
                .hdr_buf = hdr_bytes,
                .offset = 0,
                .body = owned_body,
            },
        };
        return true;
    }

    /// Drains as many serialized bytes as fit into `dst`, advancing the write state machine.
    pub fn pollWriteBytes(*_, alloc: std.mem.Allocator, dst: []u8): usize {
        let written: usize = 0;
        while (written < dst.len) {
            switch (_.write_state) {
                .idle => break,
                .writing_header => |wh| {
                    const rem = HEADER_SIZE - wh.offset;
                    const take = if (rem < dst.len - written) rem else dst.len - written;
                    @memcpy(dst[written .. written + take], wh.hdr_buf[wh.offset .. wh.offset + take]);
                    written += take;
                    _.bytes_written_total += @as(u64, @intCast(take));
                    const new_off = wh.offset + take;
                    if (new_off >= HEADER_SIZE) {
                        if (wh.body.len > 0) {
                            _.write_state = WriteState {
                                writing_body: .{
                                    .body = wh.body,
                                    .offset = 0,
                                },
                            };
                        } else {
                            _.write_state = WriteState.idle;
                            _.frames_written_total += 1;
                        }
                    } else {
                        _.write_state = WriteState {
                            writing_header: .{
                                .hdr_buf = wh.hdr_buf,
                                .offset = new_off,
                                .body = wh.body,
                            },
                        };
                    }
                },
                .writing_body => |wb| {
                    const rem = wb.body.len - wb.offset;
                    const take = if (rem < dst.len - written) rem else dst.len - written;
                    @memcpy(dst[written .. written + take], wb.body[wb.offset .. wb.offset + take]);
                    written += take;
                    _.bytes_written_total += @as(u64, @intCast(take));
                    const new_off = wb.offset + take;
                    if (new_off >= wb.body.len) {
                        unsafe { alloc.free(wb.body); }
                        _.write_state = WriteState.idle;
                        _.frames_written_total += 1;
                    } else {
                        _.write_state = WriteState {
                            writing_body: .{
                                .body = wb.body,
                                .offset = new_off,
                            },
                        };
                    }
                },
            }
        }
        return written;
    }

    /// Consumes bytes from `src` into the incremental read state machine.
    /// Returns the number of bytes consumed and a `DecodeFrameResult`.
    pub fn pollReadBytes(*_, alloc: std.mem.Allocator, src: []const u8): ReadStepResult {
        let pos: usize = 0;
        while (pos < src.len) {
            switch (_.read_state) {
                .init => {
                    let hbuf: [HEADER_SIZE]u8 = undefined;
                    @memset(&hbuf, 0);
                    _.read_state = ReadState {
                        header: .{ .buf = hbuf, .offset = 0 },
                    };
                },
                .header => |h| {
                    let hbuf = h.buf;
                    const rem = HEADER_SIZE - h.offset;
                    const take = if (rem < src.len - pos) rem else src.len - pos;
                    @memcpy(hbuf[h.offset .. h.offset + take], src[pos .. pos + take]);
                    pos += take;
                    _.bytes_read_total += @as(u64, @intCast(take));
                    const new_off = h.offset + take;
                    if (new_off < HEADER_SIZE) {
                        _.read_state = ReadState {
                            header: .{ .buf = hbuf, .offset = new_off },
                        };
                        return ReadStepResult {
                            consumed: pos,
                            result: DecodeFrameResult.need_more,
                        };
                    }
                    const decoded_hdr = switch (Header.decode(&hbuf)) {
                        .ok => |hdr| hdr,
                        .err => |he| {
                            _.read_state = ReadState.init;
                            return ReadStepResult {
                                consumed: pos,
                                result: DecodeFrameResult { err: FrameDecodeError { header: he } },
                            };
                        },
                    };
                    if (decoded_hdr.tag == Tag.Data && decoded_hdr.length > 0) {
                        const blen = @as(usize, @intCast(decoded_hdr.length));
                        if (blen > _.max_frame_size) {
                            _.read_state = ReadState.init;
                            return ReadStepResult {
                                consumed: pos,
                                result: DecodeFrameResult {
                                    err: FrameDecodeError { frame_too_large: blen },
                                },
                            };
                        }
                        const body = unsafe { alloc.alloc(u8, blen) } catch {
                            _.read_state = ReadState.init;
                            return ReadStepResult {
                                consumed: pos,
                                result: DecodeFrameResult { err: FrameDecodeError.out_of_memory },
                            };
                        };
                        _.read_state = ReadState {
                            body: .{
                                .header = decoded_hdr,
                                .body = body,
                                .offset = 0,
                            },
                        };
                    } else {
                        _.read_state = ReadState.init;
                        _.frames_read_total += 1;
                        return ReadStepResult {
                            consumed: pos,
                            result: DecodeFrameResult { frame: Frame.init(decoded_hdr, emptyFrameBody()) },
                        };
                    }
                },
                .body => |b| {
                    const rem = b.body.len - b.offset;
                    const take = if (rem < src.len - pos) rem else src.len - pos;
                    @memcpy(b.body[b.offset .. b.offset + take], src[pos .. pos + take]);
                    pos += take;
                    _.bytes_read_total += @as(u64, @intCast(take));
                    const new_off = b.offset + take;
                    if (new_off < b.body.len) {
                        _.read_state = ReadState {
                            body: .{
                                .header = b.header,
                                .body = b.body,
                                .offset = new_off,
                            },
                        };
                        return ReadStepResult {
                            consumed: pos,
                            result: DecodeFrameResult.need_more,
                        };
                    }
                    _.read_state = ReadState.init;
                    _.frames_read_total += 1;
                    return ReadStepResult {
                        consumed: pos,
                        result: DecodeFrameResult { frame: Frame.init(b.header, b.body) },
                    };
                },
            }
        }
        return ReadStepResult {
            consumed: pos,
            result: DecodeFrameResult.need_more,
        };
    }

    /// Signals EOF on the underlying transport; returns `unexpected_eof` if mid-frame.
    pub fn onEof(*_, alloc: std.mem.Allocator): FrameDecodeError? {
        switch (_.read_state) {
            .init => return null,
            .header => |h| {
                _.read_state = ReadState.init;
                if (h.offset == 0) return null;
                return FrameDecodeError.unexpected_eof;
            },
            .body => |b| {
                if (b.body.len > 0) unsafe { alloc.free(b.body); }
                _.read_state = ReadState.init;
                return FrameDecodeError.unexpected_eof;
            },
        }
    }
}

/// Output of `FrameIo.pollReadBytes`.
pub struct ReadStepResult {
    pub consumed: usize,
    pub result: DecodeFrameResult,
}

/// A stream paired with an opaque integer tag (`tagged_stream.rs`).
pub struct TaggedStream {
    pub tag: u64,
    pub stream_id: StreamId,
    pub closed: bool,

    pub static fn init(tag: u64, stream_id: StreamId): TaggedStream {
        return TaggedStream {
            tag: tag,
            stream_id: stream_id,
            closed: false,
        };
    }

    pub fn getTag(): u64 {
        return _.tag;
    }

    pub fn getStreamId(): StreamId {
        return _.stream_id;
    }

    pub fn markClosed(*_) {
        _.closed = true;
    }

    pub fn isClosed(): bool {
        return _.closed;
    }
}
