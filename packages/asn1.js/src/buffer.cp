// asn1.js/src/buffer.cp — DecoderBuffer (zero-copy cursor with save/restore) and EncoderBuffer
const std = @import("std");
import { Asn1Error } from "./constants.cp";
import { Reporter } from "./reporter.cp";

pub struct BufferState {
    pub offset: usize,
    pub length: usize,
}

/// Zero-copy ASN.1 binary input cursor with save/restore and sub-slice skipping (`DecoderBuffer`).
pub struct DecoderBuffer {
    pub base: []const u8,
    pub offset: usize,
    pub length: usize,
    pub reporter: (*Reporter)? = null,

    pub static fn init(data: []const u8): DecoderBuffer {
        return DecoderBuffer{
            base: data,
            offset: 0,
            length: data.len,
            reporter: null,
        };
    }

    pub static fn initWithReporter(data: []const u8, reporter: *Reporter): DecoderBuffer {
        return DecoderBuffer{
            base: data,
            offset: 0,
            length: data.len,
            reporter: reporter,
        };
    }

    pub fn save(): BufferState {
        return BufferState{ offset: _.offset, length: _.length };
    }

    pub fn restore(*_, state: BufferState) {
        _.offset = state.offset;
        _.length = state.length;
    }

    pub fn isEmpty(): bool {
        return _.offset >= _.length;
    }

    pub fn remaining(): usize {
        if (_.offset >= _.length) { return 0; }
        return _.length - _.offset;
    }

    pub fn peekUInt8(): !u8 {
        if (_.offset >= _.length) {
            return Asn1Error.UnexpectedEof;
        }
        return _.base[_.offset];
    }

    pub fn readUInt8(*_, fail_msg: ([]const u8)?): !u8 {
        if (_.offset + 1 > _.length) {
            if (rep := _.reporter) {
                if (m := fail_msg) {
                    rep.recordError(m) catch {};
                }
            }
            return Asn1Error.UnexpectedEof;
        }
        const b = _.base[_.offset];
        _.offset += 1;
        return b;
    }

    /// Consume `bytes` from the current buffer and return a sub-`DecoderBuffer` over those bytes.
    pub fn skip(*_, bytes: usize, fail_msg: ([]const u8)?): !DecoderBuffer {
        if (_.offset + bytes > _.length) {
            if (rep := _.reporter) {
                if (m := fail_msg) {
                    rep.recordError(m) catch {};
                }
            }
            return Asn1Error.UnexpectedEof;
        }
        const sub = DecoderBuffer{
            base: _.base,
            offset: _.offset,
            length: _.offset + bytes,
            reporter: _.reporter,
        };
        _.offset += bytes;
        return sub;
    }

    /// Return the remaining raw bytes slice from `offset` to `length`.
    pub fn raw(): []const u8 {
        if (_.offset >= _.length) { return _.base[0..0]; }
        return _.base[_.offset.._.length];
    }

    /// Return raw bytes between a saved state and the current offset.
    pub fn rawSince(state: BufferState): []const u8 {
        if (state.offset >= _.offset) { return _.base[0..0]; }
        return _.base[state.offset.._.offset];
    }

    /// Consume all remaining bytes and return them as a slice.
    pub fn readAll(*_): []const u8 {
        const res = _.raw();
        _.offset = _.length;
        return res;
    }
}

/// Chunked output buffer for ASN.1 DER encoding (`EncoderBuffer`).
pub struct EncoderBuffer {
    allocator: std.mem.Allocator,
    data: std.ArrayList(u8),

    pub static fn init(allocator: std.mem.Allocator): EncoderBuffer {
        return EncoderBuffer{
            allocator: allocator,
            data: std.ArrayList(u8).empty,
        };
    }

    pub static fn fromSlice(allocator: std.mem.Allocator, bytes: []const u8): !EncoderBuffer {
        let eb = EncoderBuffer.init(allocator);
        errdefer eb.deinit();
        try eb.appendSlice(bytes);
        return eb;
    }

    pub fn deinit(*_) {
        _.data.deinit(_.allocator);
    }

    pub fn appendByte(*_, b: u8): !void {
        try _.data.append(_.allocator, b);
    }

    pub fn appendSlice(*_, bytes: []const u8): !void {
        try _.data.appendSlice(_.allocator, bytes);
    }

    pub fn appendBuffer(*_, other: *const EncoderBuffer): !void {
        try _.data.appendSlice(_.allocator, other.data.items);
    }

    pub fn len(): usize {
        return _.data.items.len;
    }

    pub fn asSlice(): []const u8 {
        return _.data.items;
    }

    pub fn join(allocator: std.mem.Allocator): ![]u8 {
        return try unsafe { allocator.dupe(u8, _.data.items) };
    }

    pub fn toOwnedSlice(*_): ![]u8 {
        return try _.data.toOwnedSlice(_.allocator);
    }
}
