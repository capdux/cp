//! Chunked streaming LZMA decompressor (`Stream`) mirroring `lzma_rs::decompress::Stream`.

const std = @import("std");
import { Error } from "./error.cp";
import { DecompressOptions } from "./options.cp";
import { ByteCursor, ByteSink } from "./util.cp";
import { LzBuffer, LzCircularBuffer } from "./lzbuffer.cp";
import { RangeDecoder } from "./decode_rangecoder.cp";
import { DecoderState, LzmaParams } from "./decode_lzma.cp";

const MIN_HEADER_LEN: usize = 5;
const MAX_HEADER_LEN: usize = MIN_HEADER_LEN + 8;
const START_BYTES: usize = 5;
const MAX_TMP_LEN: usize = MAX_HEADER_LEN + START_BYTES;

struct RunState {
    decoder: DecoderState,
    range: u32,
    code: u32,
    output: LzBuffer,

    pub fn deinit(*_) {
        _.decoder.deinit();
        _.output.deinit();
    }
}

const StreamState = union(enum) {
    Header: void,
    Data: RunState,
    Failed: void,
};

/// Streaming LZMA decompressor that accepts arbitrarily split input chunks via `write()`
/// and flushes / validates end-of-stream on `finish()`.
pub struct Stream {
    allocator: std.mem.Allocator,
    sink: ByteSink,
    tmp: [MAX_TMP_LEN]u8,
    tmp_len: usize,
    state: StreamState,
    options: DecompressOptions,

    /// Initialize a new streaming LZMA decompressor with default options.
    pub static fn new(allocator: std.mem.Allocator) -> Stream {
        return Stream.newWithOptions(allocator, DecompressOptions.defaultValue());
    }

    /// Initialize a new streaming LZMA decompressor with custom options.
    pub static fn newWithOptions(allocator: std.mem.Allocator, options: DecompressOptions) -> Stream {
        let s = Stream {
            allocator: allocator,
            sink: ByteSink.init(allocator),
            tmp: undefined,
            tmp_len: 0,
            state: StreamState { Header: {} },
            options: options,
        };
        @memset(&s.tmp, 0);
        return s;
    }

    /// Returns a read-only view of all decompressed bytes flushed to the output sink so far.
    pub fn outputBytes() -> []const u8 {
        return _.sink.items();
    }

    /// Feeds a chunk of compressed LZMA bytes into the streaming decoder.
    pub fn write(*_, data: []const u8) -> Error!usize {
        let input = ByteCursor.init(data);

        switch (_.state) {
            .Failed => return error.LzmaError,
            .Header => {
                // Append incoming bytes into tmp buffer until we have enough to read header + 5 start bytes.
                const avail_space = MAX_TMP_LEN - _.tmp_len;
                const to_copy = if (data.len < avail_space) data.len else avail_space;
                if (to_copy > 0) {
                    @memcpy(_.tmp[_.tmp_len .. _.tmp_len + to_copy], data[0..to_copy]);
                    _.tmp_len += to_copy;
                    input.consume(to_copy);
                }

                let tmp_cursor = ByteCursor.init(_.tmp[0.._.tmp_len]);
                let parsed_params: LzmaParams? = null;
                let parse_fatal = false;
                let got_header = true;
                const p_res = LzmaParams.readHeader(&tmp_cursor, &_.options) catch |e| blk: {
                    got_header = false;
                    if (e != error.HeaderTooShort) {
                        parse_fatal = true;
                    }
                    break :blk LzmaParams.new(
                        .{ .lc = 0, .lp = 0, .pb = 0 },
                        0x1000,
                        null,
                    );
                };
                if (got_header) {
                    parsed_params = p_res;
                }
                if (parse_fatal) {
                    _.state = StreamState { Failed: {} };
                    return error.LzmaError;
                }

                if (params := parsed_params) {
                    if (rc := RangeDecoder.new(&tmp_cursor) catch null) {
                        let dec_state = try DecoderState.new(_.allocator, params.properties, params.unpacked_size);
                        errdefer dec_state.deinit();
                        const lz_buf = LzBuffer {
                            Circular: LzCircularBuffer.fromStream(
                                _.allocator,
                                &_.sink,
                                @as(usize, params.dict_size),
                                _.options.memlimit orelse std.math.maxInt(usize),
                            ),
                        };
                        _.state = StreamState {
                            Data: RunState {
                                decoder: dec_state,
                                range: rc.range,
                                code: rc.code,
                                output: lz_buf,
                            },
                        };

                        // Shift leftover bytes in tmp_cursor to front of tmp buffer
                        const consumed = tmp_cursor.pos;
                        const rem = _.tmp_len - consumed;
                        if (rem > 0) {
                            let tmp_copy = _.tmp;
                            @memcpy(_.tmp[0..rem], tmp_copy[consumed.._.tmp_len]);
                        }
                        _.tmp_len = rem;

                        // Process any leftover tmp bytes plus remaining input bytes
                        try _.processBufferedAndInput(&input);
                    } else {
                        // Need more bytes for initial 5-byte RangeDecoder start
                        return data.len;
                    }
                }
            },
            .Data => {
                try _.processBufferedAndInput(&input);
            },
        }

        return data.len;
    }

    fn processBufferedAndInput(*_, input: *ByteCursor) -> Error!void {
        switch (_.state) {
            .Data => |*rs| {
                if (_.tmp_len > 0) {
                    let tmp_cursor = ByteCursor.init(_.tmp[0.._.tmp_len]);
                    let rc = RangeDecoder.fromParts(&tmp_cursor, rs.range, rs.code);
                    rs.decoder.processStream(&rs.output, &rc) catch |e| {
                        rs.deinit();
                        _.state = StreamState { Failed: {} };
                        return e;
                    };
                    rs.range = rc.range;
                    rs.code = rc.code;
                    _.tmp_len = 0;
                }
                if (!input.isEof()) {
                    let rc = RangeDecoder.fromParts(input, rs.range, rs.code);
                    rs.decoder.processStream(&rs.output, &rc) catch |e| {
                        rs.deinit();
                        _.state = StreamState { Failed: {} };
                        return e;
                    };
                    rs.range = rc.range;
                    rs.code = rc.code;
                }
            },
            else => {},
        }
    }

    /// Finalizes the stream, performs end-of-stream validation (unless `allow_incomplete`),
    /// flushes all remaining buffered output, and returns the owned decompressed slice.
    pub fn finish(*_) -> Error![]u8 {
        switch (_.state) {
            .Failed => return error.LzmaError,
            .Header => {
                if (_.tmp_len > 0) {
                    return error.LzmaError;
                }
                return _.sink.toOwnedSlice();
            },
            .Data => |*rs| {
                if (!_.options.allow_incomplete) {
                    let empty_cursor = ByteCursor.init(_.tmp[0.._.tmp_len]);
                    let rc = RangeDecoder.fromParts(&empty_cursor, rs.range, rs.code);
                    rs.decoder.process(&rs.output, &rc) catch |e| {
                        rs.deinit();
                        _.state = StreamState { Failed: {} };
                        return e;
                    };
                }
                rs.output.finish() catch |e| {
                    rs.decoder.deinit();
                    _.state = StreamState { Failed: {} };
                    return e;
                };
                rs.decoder.deinit();
                _.state = StreamState { Header: {} };
                _.tmp_len = 0;
                return _.sink.toOwnedSlice();
            },
        }
    }

    /// Releases all resources owned by this `Stream`.
    pub fn deinit(*_) {
        switch (_.state) {
            .Data => |*rs| rs.deinit(),
            else => {},
        }
        _.state = StreamState { Header: {} };
        _.sink.deinit();
    }
}
